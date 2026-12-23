// SPDX-License-Identifier: GPL-3.0-only

//! Hybrid Mount VFS wire protocol: a single `hm_payload` page passed to
//! `add_key("hybridmount", "trigger", &payload_ptr)`. Byte codec only.

use crate::errors::{Error, Result};
use crate::mount::vfs::rule::{VfsAction, VfsRule};

/// Must match `HYBRIDMOUNT_MAGIC_SIG` in `module/vfs/src/hybridmount.h`; the kernel
/// rejects the page with `-EFAULT` before parsing if it does not.
pub const MAGIC: u64 = 0x4859_4252_4944_4D4F;
pub const NOMOUNT_MAGIC: u64 = 0x004E_4F4D_4F55_4E54;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum RuleFormat {
    #[default]
    HybridMount,
    NomountLegacy,
    Nomount22,
    Nomount23,
    Nomount24 {
        multipage: bool,
    },
}

impl RuleFormat {
    const fn supports_uid_ranges(self) -> bool {
        matches!(
            self,
            Self::Nomount22 | Self::Nomount23 | Self::Nomount24 { .. }
        )
    }

    const fn extra_bytes(self) -> usize {
        if self.supports_uid_ranges() { 12 } else { 0 }
    }

    pub const fn payload_len(self) -> usize {
        match self {
            Self::Nomount24 { multipage: true } => MULTIPAGE_LEN,
            _ => PAYLOAD_LEN,
        }
    }

    // New v24 kernels fold the unrestricted range into the global rule.
    // Earlier v24 kernels still store the explicit endpoints.
    pub fn matches_scope(self, requested: UidScope, listed: UidScope) -> bool {
        requested == listed
            || (matches!(self, Self::Nomount24 { .. })
                && requested == UidScope::new(0, u32::MAX, 0, 0)
                && listed == 0.into())
    }

    fn write_uid_range(self, out: &mut Vec<u8>, scope: UidScope) {
        if self.supports_uid_ranges() {
            let range = scope.range.unwrap_or(UidRange {
                uid_end: scope.uid,
                deny_start: 0,
                deny_end: 0,
            });
            for value in [range.uid_end, range.deny_start, range.deny_end] {
                out.extend_from_slice(&value.to_le_bytes());
            }
        }
    }

    fn check_scope(self, scope: UidScope) -> Result<()> {
        if scope.range.is_some() && !self.supports_uid_ranges() {
            return Err(Error::VfsProtocol {
                detail: "UID ranges and exclusions require NoMount protocol 22, 23 or 24".into(),
            });
        }
        if self == Self::Nomount22
            && let Some(range) = scope.range
            && range.deny_start != 0
            && range.deny_start == scope.uid
        {
            return Err(Error::VfsProtocol {
                detail: "NoMount protocol 22 cannot exclude the first UID of a range".into(),
            });
        }
        Ok(())
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, serde::Serialize)]
pub struct UidRange {
    pub uid_end: u32,
    pub deny_start: u32,
    pub deny_end: u32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, serde::Serialize)]
pub struct UidScope {
    pub uid: u32,
    #[serde(flatten)]
    pub range: Option<UidRange>,
}

impl UidScope {
    pub fn new(uid: u32, uid_end: u32, deny_start: u32, deny_end: u32) -> Self {
        Self {
            uid,
            range: (uid_end != uid || deny_start != 0 || deny_end != 0).then_some(UidRange {
                uid_end,
                deny_start,
                deny_end,
            }),
        }
    }
}

impl From<u32> for UidScope {
    fn from(uid: u32) -> Self {
        Self { uid, range: None }
    }
}

pub const PAYLOAD_LEN: usize = 4096;
// NoMount v24 accepts up to 1 MiB. Use its 64 KiB probe/list size for
// bounded batches as well. Each individual path must still fit PATH_MAX.
pub const MULTIPAGE_LEN: usize = 64 * 1024;
const HEADER_LEN: usize = 28;
pub const BUFFER_LEN: usize = PAYLOAD_LEN - HEADER_LEN;
pub const RULE_HEADER_LEN: usize = 12;
/// u32 uid followed by a u16 path length and the path bytes.
pub const DEL_HEADER_LEN: usize = 6;

pub const FLAG_VIRTUAL_DIR: u32 = 1 << 1;

/// A directory retained solely to connect surviving child rules.
pub(crate) fn is_derived_parent(flags: u32, real_path: &str) -> bool {
    flags & FLAG_VIRTUAL_DIR != 0 && flags & !(1 | FLAG_VIRTUAL_DIR) == 0 && real_path.is_empty()
}
pub const FLAG_WHITEOUT: u32 = 1 << 2;
/// Combined with a directory rule: the directory stays visible, real entries are
/// hidden and only injected children show through.
pub const FLAG_OPAQUE: u32 = 1 << 3;

// Command numbers must match the kernel enum and remain stable across releases.
//
// `allow` rather than `expect`: the crate-level allow(dead_code) in main.rs covers the
// non-Linux targets, where `expect` would trip unfulfilled_lint_expectations under
// -D warnings.
#[allow(dead_code)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum NmCommand {
    GetVersion = 1,
    AddRule = 2,
    DelRule = 3,
    AddUid = 4,
    DelUid = 5,
    ClearAll = 6,
    ClearRules = 7,
    ClearUids = 8,
    GetList = 9,
    GetUids = 10,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct EncodedRule {
    pub flags: u32,
    pub virtual_path: Vec<u8>,
    pub real_path: Vec<u8>,
}

impl EncodedRule {
    pub fn record_len(&self) -> usize {
        RULE_HEADER_LEN + self.virtual_path.len() + self.real_path.len()
    }

    #[cfg(test)]
    pub fn write_into(&self, out: &mut Vec<u8>, uid: u32) {
        self.write_record(out, uid.into(), RuleFormat::HybridMount);
    }

    fn write_record(&self, out: &mut Vec<u8>, scope: UidScope, format: RuleFormat) {
        // NoMount treats OPAQUE alone as a backed directory and requires a
        // real path. HM's .replace is a pathless virtual directory.
        let flags = if matches!(format, RuleFormat::Nomount24 { .. }) && self.flags == FLAG_OPAQUE {
            FLAG_OPAQUE | FLAG_VIRTUAL_DIR
        } else {
            self.flags
        };
        out.extend_from_slice(&flags.to_le_bytes());
        // ADD_RULE reads each record's uid, not the payload's target_uid.
        out.extend_from_slice(&scope.uid.to_le_bytes());
        format.write_uid_range(out, scope);
        out.extend_from_slice(&(self.virtual_path.len() as u16).to_le_bytes());
        out.extend_from_slice(&(self.real_path.len() as u16).to_le_bytes());
        out.extend_from_slice(&self.virtual_path);
        out.extend_from_slice(&self.real_path);
    }
}

pub fn encode_rule(rule: &VfsRule) -> Result<EncodedRule> {
    match &rule.action {
        VfsAction::Inject {
            virtual_path,
            real_path,
        } => Ok(EncodedRule {
            flags: 0,
            virtual_path: virtual_path.as_bytes().to_vec(),
            real_path: real_path.to_string_lossy().as_bytes().to_vec(),
        }),
        VfsAction::Whiteout { virtual_path } => Ok(EncodedRule {
            flags: FLAG_WHITEOUT,
            virtual_path: virtual_path.as_bytes().to_vec(),
            real_path: Vec::new(),
        }),
        VfsAction::OpaqueDir { virtual_path } => Ok(EncodedRule {
            flags: FLAG_OPAQUE,
            virtual_path: virtual_path.as_bytes().to_vec(),
            real_path: Vec::new(),
        }),
    }
}

pub fn build_payload(cmd: NmCommand, target_uid: u32, buffer: &[u8]) -> Result<Vec<u8>> {
    build_batch(cmd, target_uid, buffer, RuleFormat::HybridMount)
}

fn build_batch(
    cmd: NmCommand,
    target_uid: u32,
    buffer: &[u8],
    format: RuleFormat,
) -> Result<Vec<u8>> {
    let capacity = format.payload_len() - HEADER_LEN;
    if buffer.len() > capacity {
        return Err(Error::VfsProtocol {
            detail: format!("buffer {} exceeds {capacity}", buffer.len()),
        });
    }
    let mut page = vec![0_u8; (HEADER_LEN + buffer.len()).max(PAYLOAD_LEN)];
    page[0..8].copy_from_slice(&MAGIC.to_le_bytes());
    page[8..12].copy_from_slice(&(cmd as u32).to_le_bytes());
    page[12..16].copy_from_slice(&target_uid.to_le_bytes());
    // The kernel leaves status at -1 unless it handled this payload.
    page[16..20].copy_from_slice(&(-1_i32).to_le_bytes());
    page[24..28].copy_from_slice(&(buffer.len() as u32).to_le_bytes());
    page[28..28 + buffer.len()].copy_from_slice(buffer);
    Ok(page)
}

#[cfg(test)]
pub fn build_add_rule_payloads(rules: &[EncodedRule], uid: u32) -> Result<Vec<Vec<u8>>> {
    build_add_rule_payloads_for(rules, uid, RuleFormat::HybridMount)
}

pub fn build_add_rule_payloads_for(
    rules: &[EncodedRule],
    scope: impl Into<UidScope>,
    format: RuleFormat,
) -> Result<Vec<Vec<u8>>> {
    let scope = scope.into();
    format.check_scope(scope)?;
    let uid = scope.uid;
    let capacity = format.payload_len() - HEADER_LEN;
    let mut payloads = Vec::new();
    let mut buffer: Vec<u8> = Vec::new();
    for rule in rules {
        if !matches!(
            format,
            RuleFormat::HybridMount | RuleFormat::Nomount24 { .. }
        ) && rule.flags & FLAG_OPAQUE != 0
        {
            return Err(Error::VfsProtocol {
                detail: "opaque directory rules require hybridmount or NoMount protocol 24".into(),
            });
        }
        let record_len = rule.record_len() + format.extra_bytes();
        if record_len > capacity || rule.virtual_path.len() >= 4096 || rule.real_path.len() >= 4096
        {
            return Err(Error::VfsProtocol {
                detail: format!("single rule needs {record_len} bytes"),
            });
        }
        if buffer.len() + record_len > capacity {
            payloads.push(build_batch(NmCommand::AddRule, uid, &buffer, format)?);
            buffer.clear();
        }
        rule.write_record(&mut buffer, scope, format);
    }
    if !buffer.is_empty() {
        payloads.push(build_batch(NmCommand::AddRule, uid, &buffer, format)?);
    }
    Ok(payloads)
}

#[cfg(test)]
pub fn build_del_rule_payloads(paths: &[Vec<u8>], uid: u32) -> Result<Vec<Vec<u8>>> {
    build_del_rule_payloads_for(paths, uid, RuleFormat::HybridMount)
}

pub fn build_del_rule_payloads_for(
    paths: &[Vec<u8>],
    scope: impl Into<UidScope>,
    format: RuleFormat,
) -> Result<Vec<Vec<u8>>> {
    let scope = scope.into();
    format.check_scope(scope)?;
    let uid = scope.uid;
    let capacity = format.payload_len() - HEADER_LEN;
    let mut payloads = Vec::new();
    let mut buffer: Vec<u8> = Vec::new();
    for path in paths {
        let record_len = DEL_HEADER_LEN + format.extra_bytes() + path.len();
        if record_len > capacity || path.len() >= 4096 {
            return Err(Error::VfsProtocol {
                detail: format!("single del rule needs {record_len} bytes"),
            });
        }
        if buffer.len() + record_len > capacity {
            payloads.push(build_batch(NmCommand::DelRule, uid, &buffer, format)?);
            buffer.clear();
        }
        buffer.extend_from_slice(&uid.to_le_bytes());
        format.write_uid_range(&mut buffer, scope);
        buffer.extend_from_slice(&(path.len() as u16).to_le_bytes());
        buffer.extend_from_slice(path);
    }
    if !buffer.is_empty() {
        payloads.push(build_batch(NmCommand::DelRule, uid, &buffer, format)?);
    }
    Ok(payloads)
}

/// `-ENOENT`: no such rule.
const KERNEL_ENOENT: i32 = -2;
/// `-EEXIST`: the uid is already isolated.
const KERNEL_EEXIST: i32 = -17;

/// Read a fixed-size field, checking that the response is long enough to hold it.
fn field<const N: usize>(payload: &[u8], offset: usize, name: &str) -> Result<[u8; N]> {
    let end = offset + N;
    payload
        .get(offset..end)
        .and_then(|raw| raw.try_into().ok())
        .ok_or_else(|| Error::VfsProtocol {
            detail: format!(
                "response is {} bytes, expected at least {end} for the {name} field",
                payload.len()
            ),
        })
}

fn read_status(payload: &[u8]) -> Result<i32> {
    Ok(i32::from_le_bytes(field(payload, 16, "status")?))
}

fn read_arg1(payload: &[u8]) -> Result<u32> {
    Ok(u32::from_le_bytes(field(payload, 20, "arg1")?))
}

fn read_data_size(payload: &[u8]) -> Result<u32> {
    Ok(u32::from_le_bytes(field(payload, 24, "data_size")?))
}

fn ensure_status_allowing(payload: &[u8], allowed: &[i32]) -> Result<()> {
    let status = read_status(payload)?;
    if status < 0 && !allowed.contains(&status) {
        return Err(Error::VfsProtocol {
            detail: format!("kernel returned status {status}"),
        });
    }
    Ok(())
}

pub fn ensure_status(payload: &[u8]) -> Result<()> {
    ensure_status_allowing(payload, &[])
}

/// Tolerates `-ENOENT` so that deleting a rule that was never installed is not an error,
/// but still requires the batch cursor to be fully consumed.
pub fn ensure_status_allow_enoent(payload: &[u8]) -> Result<()> {
    ensure_status_allowing(payload, &[KERNEL_ENOENT])?;
    ensure_full_cursor(payload)
}

/// Tolerates `-EEXIST`: adding an isolated uid is idempotent.
pub fn ensure_status_allow_eexist(payload: &[u8]) -> Result<()> {
    ensure_status_allowing(payload, &[KERNEL_EEXIST])
}

/// On failure the kernel reports the first error's errno, with `arg1` set to the offset
/// of the record that failed.
pub fn ensure_consumed(payload: &[u8]) -> Result<()> {
    let status = read_status(payload)?;
    if status < 0 {
        return Err(Error::VfsProtocol {
            detail: format!(
                "kernel returned status {status} for the record at offset {}",
                read_arg1(payload)?
            ),
        });
    }
    ensure_full_cursor(payload)
}

/// A short cursor means records were left unprocessed, so the batch must not be treated
/// as applied even when status is 0 or `-ENOENT`.
fn ensure_full_cursor(payload: &[u8]) -> Result<()> {
    let arg1 = read_arg1(payload)?;
    let data_size = read_data_size(payload)?;
    if arg1 != data_size {
        return Err(Error::VfsProtocol {
            detail: format!("kernel consumed {arg1} of {data_size} bytes"),
        });
    }
    Ok(())
}

pub fn parse_version(payload: &[u8]) -> Result<String> {
    ensure_status(payload)?;
    // Clamp before adding to 28: len is a u32 and would overflow usize on 32-bit targets.
    let len = read_data_size(payload)? as usize;
    if len > BUFFER_LEN {
        return Err(Error::VfsProtocol {
            detail: format!("version length {len} exceeds {BUFFER_LEN}"),
        });
    }
    let raw = payload
        .get(28..28 + len)
        .ok_or_else(|| Error::VfsProtocol {
            detail: format!("response is too short for a {len} byte version"),
        })?;
    let text = std::str::from_utf8(raw).map_err(|_| Error::VfsProtocol {
        detail: "version is not valid utf-8".to_owned(),
    })?;
    Ok(text.trim().to_owned())
}

/// One rule as `GET_LIST` reports it. Paths are decoded lossily: a diagnostic listing
/// must not fail on a path the kernel accepted as opaque bytes.
#[derive(Clone, Debug, PartialEq, Eq, serde::Serialize)]
pub struct ListedRule {
    pub flags: u32,
    #[serde(flatten)]
    pub scope: UidScope,
    pub virtual_path: String,
    pub real_path: String,
}

/// Echo the provider cursor verbatim, including v24's bucket and skip count.
pub fn build_list_payload(cmd: NmCommand, cursor: u32, format: RuleFormat) -> Result<Vec<u8>> {
    let mut page = build_payload(cmd, 0, &[])?;
    page.resize(format.payload_len(), 0);
    page[20..24].copy_from_slice(&cursor.to_le_bytes());
    Ok(page)
}

/// Limit reads to the returned mapping even on 32-bit targets.
fn response_body(payload: &[u8]) -> Result<&[u8]> {
    let len = read_data_size(payload)? as usize;
    payload
        .get(HEADER_LEN..)
        .and_then(|body| body.get(..len))
        .ok_or_else(|| Error::VfsProtocol {
            detail: format!("response is too short for its {len} byte body"),
        })
}

/// `GET_LIST` records plus the index of the next rule. Unlike the batch commands, `arg1`
/// is a rule index rather than a byte offset, so `ensure_full_cursor` does not apply.
#[cfg(test)]
pub fn parse_list(payload: &[u8]) -> Result<(Vec<ListedRule>, u32)> {
    parse_list_for(payload, RuleFormat::HybridMount)
}

pub fn parse_list_for(payload: &[u8], format: RuleFormat) -> Result<(Vec<ListedRule>, u32)> {
    let extra = format.extra_bytes();
    let header_len = RULE_HEADER_LEN + extra;
    ensure_status(payload)?;
    let body = response_body(payload)?;
    let mut rules = Vec::new();
    let mut pos = 0;

    while pos < body.len() {
        let header = body
            .get(pos..pos + header_len)
            .ok_or_else(|| Error::VfsProtocol {
                detail: format!("truncated rule header at offset {pos}"),
            })?;
        let flags = u32::from_le_bytes(field(header, 0, "rule flags")?);
        let uid = u32::from_le_bytes(field(header, 4, "rule uid")?);
        let v_len = u16::from_le_bytes(field(header, 8 + extra, "rule v_len")?) as usize;
        let r_len = u16::from_le_bytes(field(header, 10 + extra, "rule r_len")?) as usize;
        pos += header_len;

        let paths = body
            .get(pos..pos + v_len + r_len)
            .ok_or_else(|| Error::VfsProtocol {
                detail: format!(
                    "rule at offset {pos} claims {} path bytes but the batch ends early",
                    v_len + r_len
                ),
            })?;
        let (virtual_path, real_path) = paths.split_at(v_len);
        let scope = if format.supports_uid_ranges() {
            UidScope::new(
                uid,
                u32::from_le_bytes(field(header, 8, "rule uid_end")?),
                u32::from_le_bytes(field(header, 12, "rule deny_start")?),
                u32::from_le_bytes(field(header, 16, "rule deny_end")?),
            )
        } else {
            uid.into()
        };
        rules.push(ListedRule {
            flags,
            scope,
            virtual_path: String::from_utf8_lossy(virtual_path).into_owned(),
            real_path: String::from_utf8_lossy(real_path).into_owned(),
        });
        pos += v_len + r_len;
    }

    Ok((rules, read_arg1(payload)?))
}

/// Isolated uids plus the index of the next uid to read.
pub fn parse_uids(payload: &[u8]) -> Result<(Vec<u32>, u32)> {
    ensure_status(payload)?;
    let body = response_body(payload)?;
    if body.len() % std::mem::size_of::<u32>() != 0 {
        return Err(Error::VfsProtocol {
            detail: format!(
                "uid batch of {} bytes is not a whole number of u32",
                body.len()
            ),
        });
    }
    let uids = body
        .as_chunks::<4>()
        .0
        .iter()
        .map(|word| u32::from_le_bytes(*word))
        .collect();

    Ok((uids, read_arg1(payload)?))
}

/// Reads every page of a listing command. Both listing commands return a next-index in
/// `arg1` and an empty batch at the end.
pub fn paginate<T, F, P>(mut fetch: F, parse: P) -> Result<Vec<T>>
where
    F: FnMut(u32) -> Result<Vec<u8>>,
    P: Fn(&[u8]) -> Result<(Vec<T>, u32)>,
{
    let mut cursor = 0_u32;
    let mut all = Vec::new();
    loop {
        let payload = fetch(cursor)?;
        let (mut batch, next) = parse(&payload)?;
        // NoMount v23 can mark a nonempty page as the last one.
        if next == u32::MAX {
            all.append(&mut batch);
            return Ok(all);
        }
        if batch.is_empty() && read_data_size(&payload)? == 0 {
            return Ok(all);
        }
        // A non-empty batch that does not move the cursor would loop forever.
        if next <= cursor {
            return Err(Error::VfsProtocol {
                detail: format!(
                    "kernel returned cursor {next} for {} records requested from {cursor}",
                    batch.len()
                ),
            });
        }
        all.append(&mut batch);
        cursor = next;
    }
}

#[cfg(test)]
#[path = "protocol_tests.rs"]
mod tests;

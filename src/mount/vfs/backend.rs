// SPDX-License-Identifier: GPL-3.0-only

//! VFS kernel provider binding and per-channel protocol negotiation.

use crate::errors::{Error, Result};
use crate::mount::vfs::protocol::{self, EncodedRule, NmCommand, RuleFormat};
use crate::mount::vfs::sys::{self, KeyringChannel, PageBuffer};

/// Hybrid Mount protocol versions.
pub const SUPPORTED_VERSIONS: &[&str] = &["hm1"];
pub const NOMOUNT_VERSIONS: &[&str] = &["20", "21", "22", "23", "24"];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum VfsProvider {
    Hm,
    Nomount,
}

impl VfsProvider {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::Hm => "hm",
            Self::Nomount => "nomount",
        }
    }
}

pub trait VfsKernel {
    fn version(&mut self) -> Result<String>;
    fn apply_rules(&mut self, rules: &[EncodedRule]) -> Result<()>;
    fn add_uids(&mut self, uids: &[u32]) -> Result<()>;
    /// Deletes the given rules only, leaving rules from other sources in place.
    fn remove_rules(&mut self, rules: &[EncodedRule]) -> Result<()>;
    /// Every rule currently installed, so a caller can verify a batch actually landed.
    fn list_rules(&mut self) -> Result<Vec<protocol::ListedRule>>;
}

pub struct KeyringKernel {
    page: PageBuffer,
    channel: KeyringChannel,
    format: RuleFormat,
}

impl KeyringKernel {
    pub fn new(channel: KeyringChannel) -> Result<Self> {
        let page = PageBuffer::new(protocol::PAYLOAD_LEN).map_err(Error::Io)?;
        Ok(Self {
            page,
            channel,
            format: RuleFormat::HybridMount,
        })
    }

    pub fn channel(&self) -> KeyringChannel {
        self.channel
    }

    pub fn provider(&self) -> VfsProvider {
        match self.channel {
            KeyringChannel::Hybridmount => VfsProvider::Hm,
            KeyringChannel::Nomount => VfsProvider::Nomount,
        }
    }

    pub fn format(&self) -> RuleFormat {
        self.format
    }

    pub fn require_supported(&mut self) -> Result<String> {
        let version = self.version()?;
        self.format = negotiate_format(self.channel, &version, |request| self.exchange(request))?;
        Ok(version)
    }

    /// Reads every page of one listing command through this channel.
    fn list<T, P>(&mut self, command: NmCommand, parse: P) -> Result<Vec<T>>
    where
        P: Fn(&[u8]) -> Result<(Vec<T>, u32)>,
    {
        protocol::paginate(
            |cursor| {
                let page = protocol::build_list_payload(command, cursor, self.format)?;
                self.exchange(&page)
            },
            parse,
        )
    }

    /// Every isolated uid currently installed in the provider.
    pub fn list_uids(&mut self) -> Result<Vec<u32>> {
        self.list(NmCommand::GetUids, protocol::parse_uids)
    }

    /// Reuse the aligned mapping for smaller requests after a multipage probe.
    pub(crate) fn exchange(&mut self, request: &[u8]) -> Result<Vec<u8>> {
        let len = request.len();
        let limit = match self.channel {
            KeyringChannel::Hybridmount => protocol::PAYLOAD_LEN,
            KeyringChannel::Nomount => protocol::MULTIPAGE_LEN,
        };
        if !(protocol::PAYLOAD_LEN..=limit).contains(&len) {
            return Err(Error::VfsProtocol {
                detail: format!("invalid request length {len} for {:?}", self.channel),
            });
        }
        if self.page.as_mut_slice().len() < len {
            self.page = PageBuffer::new(limit).map_err(Error::Io)?;
        }
        let page = &mut self.page.as_mut_slice()[..len];
        page.copy_from_slice(request);
        if self.channel == KeyringChannel::Nomount {
            page[..8].copy_from_slice(&protocol::NOMOUNT_MAGIC.to_le_bytes());
        }
        sys::add_key(page, self.channel).map_err(Error::Io)?;
        Ok(page.to_vec())
    }
}

/// Older built-in providers return ECANCELED even when they reject the magic.
/// Preserve this distinction instead of reporting that the provider is absent.
pub(crate) fn parse_version_response(response: &[u8]) -> Result<String> {
    if response.get(16..20) == Some((-1_i32).to_le_bytes().as_slice()) {
        return Err(Error::VfsProtocol {
            detail: format!(
                "GET_VERSION payload was not processed (status=-1, magic={:#018x}); \
                 an existing hybridmount may use an older wire magic; rebuild the kernel \
                 with matching Hybrid Mount VFS sources",
                protocol::MAGIC
            ),
        });
    }
    protocol::parse_version(response)
}

impl VfsKernel for KeyringKernel {
    fn version(&mut self) -> Result<String> {
        let request = protocol::build_payload(NmCommand::GetVersion, 0, &[])?;
        let response = self.exchange(&request)?;
        match self.channel {
            KeyringChannel::Hybridmount => parse_version_response(&response),
            KeyringChannel::Nomount => protocol::parse_version(&response),
        }
    }

    fn apply_rules(&mut self, rules: &[EncodedRule]) -> Result<()> {
        for page in protocol::build_add_rule_payloads_for(rules, 0, self.format)? {
            let response = self.exchange(&page)?;
            // ADD_RULE must consume the whole batch; GET_VERSION leaves arg1 unset.
            protocol::ensure_consumed(&response)?;
        }
        Ok(())
    }

    fn add_uids(&mut self, uids: &[u32]) -> Result<()> {
        for uid in uids {
            let request = protocol::build_payload(NmCommand::AddUid, *uid, &[])?;
            let response = self.exchange(&request)?;
            // The uid table survives until reboot, so a second pipeline run in the
            // same boot sees -EEXIST even though the uid is already isolated.
            protocol::ensure_status_allow_eexist(&response)?;
        }
        Ok(())
    }

    fn remove_rules(&mut self, rules: &[EncodedRule]) -> Result<()> {
        // DEL_RULE indexes by virtual path, so only vpath is needed.
        let paths = rules
            .iter()
            .map(|rule| rule.virtual_path.clone())
            .collect::<Vec<_>>();
        for page in protocol::build_del_rule_payloads_for(&paths, 0, self.format)? {
            let response = self.exchange(&page)?;
            // The rule may be gone or never have taken effect.
            protocol::ensure_status_allow_enoent(&response)?;
        }
        Ok(())
    }

    fn list_rules(&mut self) -> Result<Vec<protocol::ListedRule>> {
        let format = self.format;
        self.list(NmCommand::GetList, |page| {
            protocol::parse_list_for(page, format)
        })
    }
}

pub(super) fn rule_format(channel: KeyringChannel, version: &str) -> Result<RuleFormat> {
    let supported = match channel {
        KeyringChannel::Hybridmount => SUPPORTED_VERSIONS,
        KeyringChannel::Nomount => NOMOUNT_VERSIONS,
    };
    let base = match channel {
        KeyringChannel::Hybridmount => version,
        KeyringChannel::Nomount => version.split_ascii_whitespace().next().unwrap_or(""),
    };
    if !supported.contains(&base) {
        return Err(Error::VfsUnsupportedVersion {
            found: version.to_owned(),
            supported: supported.join(","),
        });
    }
    Ok(match channel {
        KeyringChannel::Hybridmount => RuleFormat::HybridMount,
        KeyringChannel::Nomount if base == "22" => RuleFormat::Nomount22,
        KeyringChannel::Nomount if base == "23" => RuleFormat::Nomount23,
        KeyringChannel::Nomount if base == "24" => RuleFormat::Nomount24 { multipage: false },
        KeyringChannel::Nomount => RuleFormat::NomountLegacy,
    })
}

/// Only probe with GET_VERSION. A failed write may already have applied records.
pub(super) fn negotiate_format(
    channel: KeyringChannel,
    version: &str,
    exchange: impl FnOnce(&[u8]) -> Result<Vec<u8>>,
) -> Result<RuleFormat> {
    let format = rule_format(channel, version)?;
    if !matches!(format, RuleFormat::Nomount24 { .. }) {
        return Ok(format);
    }
    let mut probe = protocol::build_payload(NmCommand::GetVersion, 0, &[])?;
    probe.resize(protocol::MULTIPAGE_LEN, 0);
    let multipage = exchange(&probe)
        .and_then(|reply| protocol::parse_version(&reply))
        .is_ok_and(|reply| reply == version);
    Ok(RuleFormat::Nomount24 { multipage })
}

/// Opens the provider selected by the same read-only probe used by boot and status.
pub fn open_active() -> Result<KeyringKernel> {
    let mut kernel = KeyringKernel::new(super::doctor::active_channel()?)?;
    kernel.require_supported()?;
    Ok(kernel)
}

/// Binds the single active VFS kernel provider (`hybridmount` only).
///
/// 1. If a foreign NoMount implementation is present, refuse to attach.
/// 2. If the module already responds, use it without loading anything.
/// 3. Otherwise load the bundled hybridmount module and probe again.
/// 4. Still unavailable: `Ok(None)`, leaving the caller to degrade or fail.
///
/// The magic must match the kernel header's `HYBRIDMOUNT_MAGIC_SIG`; on a mismatch the
/// kernel rejects the page with `-EFAULT` and the probe fails, which degrades rather
/// than failing the boot.
pub fn select_provider(
    kernel: &mut dyn VfsKernel,
    supported: &[&str],
    foreign_nomount: bool,
    load_lkm: impl FnOnce() -> Result<()>,
) -> Result<Option<VfsProvider>> {
    if foreign_nomount {
        return Err(Error::VfsForeignNomount {
            detail: "a foreign NoMount kernel implementation is present".to_owned(),
        });
    }

    if let Ok(found) = kernel.version() {
        return classify_version(found, supported).map(Some);
    }

    load_lkm()?;

    match kernel.version() {
        Ok(found) => classify_version(found, supported).map(Some),
        Err(_) => Ok(None),
    }
}

/// Maps a probed version string onto the single supported provider.
///
/// Both callers in `select_provider` need this: an unsupported version stays fatal whether
/// it is found before or after loading, while an unanswered probe is left to the caller.
fn classify_version(found: String, supported: &[&str]) -> Result<VfsProvider> {
    if supported.contains(&found.as_str()) {
        Ok(VfsProvider::Hm)
    } else {
        Err(Error::VfsUnsupportedVersion {
            found,
            supported: supported.join(","),
        })
    }
}

#[cfg(test)]
#[path = "backend_tests.rs"]
mod tests;

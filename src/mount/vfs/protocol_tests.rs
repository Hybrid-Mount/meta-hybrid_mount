// SPDX-License-Identifier: GPL-3.0-only

use super::*;
use crate::mount::model::ModuleId;
use crate::mount::vfs::rule::{VfsAction, VfsRule};
use std::path::PathBuf;

fn response(status: i32, arg1: u32, data_size: u32) -> Vec<u8> {
    let mut page = build_payload(NmCommand::DelRule, 0, &[]).unwrap();
    page[16..20].copy_from_slice(&status.to_le_bytes());
    page[20..24].copy_from_slice(&arg1.to_le_bytes());
    page[24..28].copy_from_slice(&data_size.to_le_bytes());
    page
}

#[test]
fn payload_has_exact_wire_layout() {
    let page = build_payload(NmCommand::GetVersion, 0, &[]).unwrap();
    assert_eq!(page.len(), PAYLOAD_LEN);
    assert_eq!(&page[0..8], &MAGIC.to_le_bytes());
    assert_eq!(u32::from_le_bytes(page[8..12].try_into().unwrap()), 1);
    assert_eq!(u32::from_le_bytes(page[12..16].try_into().unwrap()), 0);
    assert_eq!(i32::from_le_bytes(page[16..20].try_into().unwrap()), -1_i32);
    assert_eq!(u32::from_le_bytes(page[20..24].try_into().unwrap()), 0);
    assert_eq!(u32::from_le_bytes(page[24..28].try_into().unwrap()), 0);
}

#[test]
fn wire_magic_and_version_match_the_kernel_header() {
    let header = include_str!("../../../module/vfs/src/hybridmount.h");

    let magic_line = header
        .lines()
        .find(|line| line.starts_with("#define HYBRIDMOUNT_MAGIC_SIG"))
        .expect("hybridmount.h is missing HYBRIDMOUNT_MAGIC_SIG");
    let raw = magic_line
        .split_whitespace()
        .nth(2)
        .and_then(|value| value.strip_suffix("ULL"))
        .expect("HYBRIDMOUNT_MAGIC_SIG is not a ULL literal");
    assert_eq!(
        u64::from_str_radix(raw.trim_start_matches("0x"), 16).unwrap(),
        MAGIC,
        "内核 HYBRIDMOUNT_MAGIC_SIG 与用户态 MAGIC 不一致，内核会以 -EFAULT 拒绝所有 payload"
    );

    let page = build_payload(NmCommand::GetVersion, 0, &[]).unwrap();
    assert_eq!(&page[0..8], b"OMDIRBYH", "小端序写入后 wire 上的 8 字节");

    let version_line = header
        .lines()
        .find(|line| line.starts_with("#define HYBRIDMOUNT_VERSION"))
        .expect("hybridmount.h is missing HYBRIDMOUNT_VERSION");
    let version = version_line
        .split('"')
        .nth(1)
        .expect("HYBRIDMOUNT_VERSION is not a string literal");
    assert!(
        crate::mount::vfs::backend::SUPPORTED_VERSIONS.contains(&version),
        "内核版本串 {version} 不在用户态 SUPPORTED_VERSIONS 内，Provider 会被判为不支持"
    );
}

#[test]
fn command_numbers_match_the_kernel_enum() {
    let header = include_str!("../../../module/vfs/src/hybridmount.h");
    let body = header
        .split_once("HM_CMD_UNSPEC = 0,")
        .unwrap()
        .1
        .split_once("};")
        .unwrap()
        .0;
    let kernel: Vec<_> = body
        .split(',')
        .map(str::trim)
        .filter(|s| !s.is_empty())
        .collect();
    let commands = [
        ("HM_CMD_GET_VERSION", NmCommand::GetVersion),
        ("HM_CMD_ADD_RULE", NmCommand::AddRule),
        ("HM_CMD_DEL_RULE", NmCommand::DelRule),
        ("HM_CMD_ADD_UID", NmCommand::AddUid),
        ("HM_CMD_DEL_UID", NmCommand::DelUid),
        ("HM_CMD_CLEAR_ALL", NmCommand::ClearAll),
        ("HM_CMD_CLEAR_RULES", NmCommand::ClearRules),
        ("HM_CMD_CLEAR_UIDS", NmCommand::ClearUids),
        ("HM_CMD_GET_LIST", NmCommand::GetList),
        ("HM_CMD_GET_UIDS", NmCommand::GetUids),
    ];
    assert_eq!(kernel, commands.map(|(name, _)| name));
    for (index, (name, command)) in commands.iter().enumerate() {
        assert_eq!(*command as usize, index + 1, "{name}");
    }
}

#[test]
fn record_layout_and_flags_match_the_kernel_structs() {
    let header: String = include_str!("../../../module/vfs/src/hybridmount.h")
        .split_whitespace()
        .collect();
    for declaration in [
        "structhm_rule_hdr{u32flags;u32uid;u16v_len;u16r_len;}__attribute__((packed));".to_owned(),
        "structhm_del_hdr{u32uid;u16v_len;}__attribute__((packed));".to_owned(),
        format!(
            "structhm_payload{{u64magic;u32cmd;u32target_uid;intstatus;u32arg1;u32data_size;charbuffer[{BUFFER_LEN}];}}__attribute__((packed));"
        ),
    ] {
        assert!(
            header.contains(&declaration),
            "kernel layout changed: {declaration}"
        );
    }
    assert_eq!(RULE_HEADER_LEN, 12);
    assert_eq!(DEL_HEADER_LEN, 6);
    assert_eq!(PAYLOAD_LEN, 28 + BUFFER_LEN);
    for (name, flag, bit) in [
        ("HM_FLAG_WHITEOUT", FLAG_WHITEOUT, 2),
        ("HM_FLAG_OPAQUE", FLAG_OPAQUE, 3),
    ] {
        assert!(header.contains(&format!("#define{name}(1<<{bit})")));
        assert_eq!(flag, 1 << bit);
    }
}

#[test]
fn add_rule_record_encodes_header_and_paths() {
    let rule = VfsRule {
        action: VfsAction::Inject {
            virtual_path: "/system/etc/hosts".to_owned(),
            real_path: PathBuf::from("/data/local/tmp/hosts"),
        },
        module_id: ModuleId::try_from("m").unwrap(),
    };
    let encoded = encode_rule(&rule).unwrap();
    assert_eq!(encoded.flags, 0);
    assert_eq!(
        encoded.record_len(),
        RULE_HEADER_LEN + "/system/etc/hosts".len() + "/data/local/tmp/hosts".len()
    );

    let pages = build_add_rule_payloads(&[encoded], 0).unwrap();
    assert_eq!(pages.len(), 1);
    let buffer = &pages[0][28..];
    assert_eq!(u32::from_le_bytes(buffer[0..4].try_into().unwrap()), 0);
    assert_eq!(u32::from_le_bytes(buffer[4..8].try_into().unwrap()), 0);
    assert_eq!(
        u16::from_le_bytes(buffer[8..10].try_into().unwrap()),
        "/system/etc/hosts".len() as u16
    );
    assert_eq!(
        u16::from_le_bytes(buffer[10..12].try_into().unwrap()),
        "/data/local/tmp/hosts".len() as u16
    );
    assert_eq!(&buffer[12..12 + 17], b"/system/etc/hosts");
    assert_eq!(
        u32::from_le_bytes(pages[0][8..12].try_into().unwrap()),
        NmCommand::AddRule as u32
    );
}

#[test]
fn whiteout_rule_sets_flag_and_empty_real_path() {
    let rule = VfsRule {
        action: VfsAction::Whiteout {
            virtual_path: "/system/etc/hidden.xml".to_owned(),
        },
        module_id: ModuleId::try_from("m").unwrap(),
    };
    let encoded = encode_rule(&rule).unwrap();
    assert_eq!(encoded.flags, FLAG_WHITEOUT);
    assert!(encoded.real_path.is_empty());
    assert_eq!(
        encoded.record_len(),
        RULE_HEADER_LEN + "/system/etc/hidden.xml".len()
    );
}

#[test]
fn batches_split_when_buffer_is_full() {
    let rule = VfsRule {
        action: VfsAction::Inject {
            virtual_path: "/system/etc/hosts".to_owned(),
            real_path: PathBuf::from("/data/local/tmp/hosts"),
        },
        module_id: ModuleId::try_from("m").unwrap(),
    };
    let repeated = vec![encode_rule(&rule).unwrap(); 200];
    let pages = build_add_rule_payloads(&repeated, 0).unwrap();
    assert!(pages.len() > 1);
    for page in &pages {
        assert_eq!(page.len(), PAYLOAD_LEN);
        let data_size = u32::from_le_bytes(page[24..28].try_into().unwrap()) as usize;
        assert!(data_size <= BUFFER_LEN);
    }
}

#[test]
fn parse_version_reads_buffer_and_len() {
    let mut page = build_payload(NmCommand::GetVersion, 0, &[]).unwrap();
    page[16..20].copy_from_slice(&0_i32.to_le_bytes());
    page[28..30].copy_from_slice(b"20");
    page[24..28].copy_from_slice(&2_u32.to_le_bytes());
    assert_eq!(parse_version(&page).unwrap(), "20");
}

#[test]
fn ensure_status_rejects_negative_kernel_status() {
    let page = response(-22, 0, 0);
    let err = ensure_status(&page).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn del_rule_record_encodes_uid_v_len_and_path() {
    let paths = vec![b"/system/etc/hosts".to_vec()];
    let pages = build_del_rule_payloads(&paths, 1000).unwrap();

    assert_eq!(pages.len(), 1);
    assert_eq!(
        u32::from_le_bytes(pages[0][8..12].try_into().unwrap()),
        NmCommand::DelRule as u32
    );
    assert_eq!(
        u32::from_le_bytes(pages[0][12..16].try_into().unwrap()),
        1000
    );
    let buffer = &pages[0][28..];
    assert_eq!(u32::from_le_bytes(buffer[0..4].try_into().unwrap()), 1000);
    assert_eq!(
        u16::from_le_bytes(buffer[4..6].try_into().unwrap()),
        "/system/etc/hosts".len() as u16
    );
    assert_eq!(&buffer[6..6 + 17], b"/system/etc/hosts");
    assert_eq!(
        u32::from_le_bytes(pages[0][24..28].try_into().unwrap()) as usize,
        DEL_HEADER_LEN + "/system/etc/hosts".len()
    );
}

#[test]
fn del_rule_payloads_split_when_buffer_is_full() {
    let path = vec![b'a'; 100];
    let paths = vec![path; 100];
    let pages = build_del_rule_payloads(&paths, 0).unwrap();

    assert!(pages.len() > 1);
    for page in &pages {
        assert_eq!(page.len(), PAYLOAD_LEN);
        let data_size = u32::from_le_bytes(page[24..28].try_into().unwrap()) as usize;
        assert!(data_size <= BUFFER_LEN);
        assert_eq!(data_size % (DEL_HEADER_LEN + 100), 0);
    }
}

#[test]
fn del_rule_rejects_path_that_does_not_fit_one_page() {
    let paths = vec![vec![b'a'; BUFFER_LEN + 1 - DEL_HEADER_LEN]];
    let err = build_del_rule_payloads(&paths, 0).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn ensure_status_allow_enoent_accepts_missing_rule() {
    assert!(ensure_status_allow_enoent(&response(-2, 0, 0)).is_ok());
}

#[test]
fn ensure_status_allow_enoent_rejects_other_negative_status() {
    let err = ensure_status_allow_enoent(&response(-22, 0, 0)).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
    assert!(!format!("{err}").is_empty());
}

#[test]
fn ensure_status_allow_enoent_rejects_truncated_batch() {
    let err = ensure_status_allow_enoent(&response(0, 6, 16)).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn ensure_status_allow_enoent_accepts_full_batch_cursor() {
    assert!(ensure_status_allow_enoent(&response(0, 16, 16)).is_ok());
}

#[test]
fn ensure_status_accepts_already_isolated_uid() {
    assert!(ensure_status_allow_eexist(&response(-17, 0, 0)).is_ok());
}

#[test]
fn ensure_consumed_accepts_full_batch_cursor() {
    assert!(ensure_consumed(&response(0, 16, 16)).is_ok());
}

#[test]
fn ensure_consumed_rejects_partial_batch_cursor() {
    let err = ensure_consumed(&response(0, 8, 16)).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn ensure_consumed_reports_first_failure_and_its_offset() {
    let err = ensure_consumed(&response(-22, 12, 16)).unwrap_err();
    let text = format!("{err}");
    assert!(text.contains("-22"), "error was {text}");
    assert!(text.contains("offset 12"), "error was {text}");
}

fn page_with_data(status: i32, cursor: u32, data: &[u8]) -> Vec<u8> {
    let mut page = response(status, cursor, data.len() as u32);
    page[28..28 + data.len()].copy_from_slice(data);
    page
}

fn listed_record(flags: u32, uid: u32, virtual_path: &str, real_path: &str) -> Vec<u8> {
    let mut record = Vec::new();
    record.extend_from_slice(&flags.to_le_bytes());
    record.extend_from_slice(&uid.to_le_bytes());
    record.extend_from_slice(&(virtual_path.len() as u16).to_le_bytes());
    record.extend_from_slice(&(real_path.len() as u16).to_le_bytes());
    record.extend_from_slice(virtual_path.as_bytes());
    record.extend_from_slice(real_path.as_bytes());
    record
}

#[test]
fn parse_list_reads_records_and_the_next_cursor() {
    let mut data = listed_record(0, 0, "/system/etc/hosts", "/data/adb/modules/m/hosts");
    data.extend(listed_record(FLAG_WHITEOUT, 10123, "/system/app/Foo", ""));
    let page = page_with_data(0, 2, &data);

    let (rules, cursor) = parse_list(&page).unwrap();

    assert_eq!(cursor, 2, "arg1 is the index of the next rule to read");
    assert_eq!(rules.len(), 2);
    assert_eq!(rules[0].flags, 0);
    assert_eq!(rules[0].scope.uid, 0);
    assert_eq!(rules[0].virtual_path, "/system/etc/hosts");
    assert_eq!(rules[0].real_path, "/data/adb/modules/m/hosts");
    assert_eq!(rules[1].flags, FLAG_WHITEOUT);
    assert_eq!(rules[1].scope.uid, 10123);
    assert_eq!(rules[1].virtual_path, "/system/app/Foo");
    assert!(rules[1].real_path.is_empty());
}

#[test]
fn parse_list_rejects_negative_status() {
    let err = parse_list(&page_with_data(-22, 0, &[])).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn parse_list_rejects_a_truncated_record_header() {
    let page = page_with_data(0, 1, &[0_u8; RULE_HEADER_LEN - 1]);
    let err = parse_list(&page).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn parse_list_rejects_paths_that_exceed_the_reported_length() {
    let mut data = vec![0_u8; RULE_HEADER_LEN];
    data[8..10].copy_from_slice(&32_u16.to_le_bytes());
    data[10..12].copy_from_slice(&32_u16.to_le_bytes());
    let err = parse_list(&page_with_data(0, 1, &data)).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn parse_list_rejects_data_size_beyond_the_buffer() {
    let mut page = response(0, 1, BUFFER_LEN as u32 + 1);
    page[28..32].copy_from_slice(b"junk");
    let err = parse_list(&page).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn parse_uids_reads_words_and_the_next_cursor() {
    let mut data = Vec::new();
    for uid in [1000_u32, 10123] {
        data.extend_from_slice(&uid.to_le_bytes());
    }

    let (uids, cursor) = parse_uids(&page_with_data(0, 2, &data)).unwrap();

    assert_eq!(uids, vec![1000, 10123]);
    assert_eq!(cursor, 2);
}

#[test]
fn parse_uids_rejects_a_length_that_is_not_whole_words() {
    let err = parse_uids(&page_with_data(0, 0, &[0_u8; 6])).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn parse_uids_rejects_negative_status() {
    let err = parse_uids(&page_with_data(-13, 0, &[])).unwrap_err();
    assert!(matches!(err, crate::errors::Error::VfsProtocol { .. }));
}

#[test]
fn build_list_payload_writes_the_cursor_into_arg1() {
    let page = build_list_payload(NmCommand::GetList, 7, RuleFormat::HybridMount).unwrap();

    assert_eq!(
        u32::from_le_bytes(page[8..12].try_into().unwrap()),
        NmCommand::GetList as u32
    );
    assert_eq!(u32::from_le_bytes(page[20..24].try_into().unwrap()), 7);
    assert_eq!(u32::from_le_bytes(page[24..28].try_into().unwrap()), 0);
}

#[test]
fn paginate_walks_the_cursor_until_the_kernel_returns_an_empty_batch() {
    let pages = [
        page_with_data(0, 2, &listed_record(0, 0, "/a", "/x")),
        page_with_data(0, 3, &listed_record(0, 0, "/b", "/y")),
        page_with_data(0, 3, &[]),
    ];
    let mut index = 0;

    let rules = paginate(
        |_cursor| {
            let page = pages[index].clone();
            index += 1;
            Ok(page)
        },
        parse_list,
    )
    .unwrap();

    assert_eq!(index, 3, "stops at the first empty batch");
    assert_eq!(rules.len(), 2);
    assert_eq!(rules[1].virtual_path, "/b");
}

#[test]
fn paginate_keeps_the_last_batch_when_nomount_signals_completion() {
    let mut calls = 0;
    let rows = paginate(
        |_| {
            calls += 1;
            assert_eq!(calls, 1, "the terminal cursor must not be sent back");
            Ok(page_with_data(0, u32::MAX, &1000_u32.to_le_bytes()))
        },
        parse_uids,
    )
    .unwrap();
    assert_eq!(rows, vec![1000]);
}

#[test]
fn paginate_asks_for_the_next_cursor_the_kernel_reported() {
    let mut seen = Vec::new();
    let pages = [
        page_with_data(0, 4, &listed_record(0, 0, "/a", "/x")),
        page_with_data(0, 4, &[]),
    ];
    let mut index = 0;

    paginate(
        |cursor| {
            seen.push(cursor);
            let page = pages[index].clone();
            index += 1;
            Ok(page)
        },
        parse_list,
    )
    .unwrap();

    assert_eq!(seen, vec![0, 4]);
}

#[test]
fn paginate_rejects_a_cursor_that_does_not_advance() {
    let mut calls = 0;
    let err = paginate(
        |_cursor| {
            calls += 1;
            Ok(page_with_data(0, 3, &listed_record(0, 0, "/a", "/x")))
        },
        parse_list,
    )
    .unwrap_err();

    let text = format!("{err}");
    assert!(text.contains("cursor"), "error was {text}");
    assert_eq!(calls, 2, "gives up as soon as the cursor stops moving");
}
#[test]
fn nomount_22_rule_records_include_uid_range_fields() {
    let rule = EncodedRule {
        flags: FLAG_WHITEOUT,
        virtual_path: b"/system/example".to_vec(),
        real_path: Vec::new(),
    };
    let pages = build_add_rule_payloads_for(&[rule], 123, RuleFormat::Nomount22).unwrap();
    let page = &pages[0];
    assert_eq!(&page[32..40], &[123, 0, 0, 0, 123, 0, 0, 0]);
    assert_eq!(&page[48..52], &[15, 0, 0, 0]);
    assert_eq!(&page[52..67], b"/system/example");
}

#[test]
fn nomount_23_adds_exclusion_of_a_nonzero_range_start() {
    let rule = EncodedRule {
        flags: 0,
        virtual_path: b"/base.apk".to_vec(),
        real_path: b"/patched.apk".to_vec(),
    };
    let scope = UidScope::new(1000, 1999, 1000, 1005);
    assert!(
        build_add_rule_payloads_for(std::slice::from_ref(&rule), scope, RuleFormat::Nomount22,)
            .is_err()
    );
    let pages = build_add_rule_payloads_for(&[rule], scope, RuleFormat::Nomount23).unwrap();
    assert_eq!(
        &pages[0][32..48],
        &[232, 3, 0, 0, 207, 7, 0, 0, 232, 3, 0, 0, 237, 3, 0, 0]
    );
}

#[test]
fn nomount_24_batches_round_trip_long_records_and_enforce_path_limits() {
    let format = RuleFormat::Nomount24 { multipage: true };
    let rule = EncodedRule {
        flags: 0,
        virtual_path: format!("/{}", "v".repeat(4094)).into_bytes(),
        real_path: format!("/{}", "r".repeat(3000)).into_bytes(),
    };
    let scope = UidScope::new(1000, 1999, 1000, 1005);
    let rules = vec![rule.clone(); 20];
    let pages = build_add_rule_payloads_for(&rules, scope, format).unwrap();
    assert!(pages.len() > 1 && pages.len() < rules.len());
    let mut count = 0;
    for mut page in pages {
        assert!(page.len() > PAYLOAD_LEN && page.len() <= MULTIPAGE_LEN);
        page[16..20].copy_from_slice(&0_i32.to_le_bytes());
        let (listed, _) = parse_list_for(&page, format).unwrap();
        assert!(listed.iter().all(
            |entry| entry.scope == scope && entry.virtual_path.as_bytes() == rule.virtual_path
        ));
        count += listed.len();
    }
    assert_eq!(count, rules.len());
    let del = build_del_rule_payloads_for(std::slice::from_ref(&rule.virtual_path), scope, format)
        .unwrap();
    assert_eq!(del[0].len(), HEADER_LEN + 18 + 4095);
    assert!(build_add_rule_payloads_for(&rules, scope, RuleFormat::Nomount23).is_err());
    let mut too_long = rule;
    too_long.virtual_path.push(b'x');
    assert!(build_add_rule_payloads_for(std::slice::from_ref(&too_long), scope, format).is_err());
    assert!(build_del_rule_payloads_for(&[too_long.virtual_path], scope, format).is_err());
}

#[test]
fn nomount_22_lists_and_deletes_single_uid_records() {
    let path = b"/system/example";
    let rule = EncodedRule {
        flags: FLAG_WHITEOUT,
        virtual_path: path.to_vec(),
        real_path: Vec::new(),
    };
    let mut page = build_add_rule_payloads_for(&[rule], 123, RuleFormat::Nomount22)
        .unwrap()
        .remove(0);
    page[16..20].copy_from_slice(&0_i32.to_le_bytes());
    page[20..24].copy_from_slice(&1_u32.to_le_bytes());
    let (rules, cursor) = parse_list_for(&page, RuleFormat::Nomount22).unwrap();
    assert_eq!(rules[0].virtual_path, "/system/example");
    assert_eq!(rules[0].scope.uid, 123);
    assert_eq!(cursor, 1);

    let pages = build_del_rule_payloads_for(&[path.to_vec()], 123, RuleFormat::Nomount22).unwrap();
    assert_eq!(&pages[0][28..36], &[123, 0, 0, 0, 123, 0, 0, 0]);
    assert_eq!(&pages[0][44..46], &[15, 0]);
    assert_eq!(&pages[0][46..61], path);
}

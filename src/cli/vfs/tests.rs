// SPDX-License-Identifier: GPL-3.0-only

use super::*;

fn command(args: &[&str]) -> Result<Command> {
    parse(
        &args.iter().map(|s| (*s).to_owned()).collect::<Vec<_>>(),
        Path::new("/work"),
    )
}

#[test]
fn rule_add_and_delete_accept_nomount_uid_scope() {
    assert!(
        command(&[
            "rule",
            "add",
            "/v",
            "/r",
            "--uid-range",
            "all",
            "--uid-excluded",
            "1000-1000",
        ])
        .is_ok()
    );
    assert!(
        command(&[
            "rule",
            "del",
            "/v",
            "--uid-range=all",
            "--uid-excluded=1000-1000",
        ])
        .is_ok()
    );
}

#[test]
fn invalid_rule_scopes_fail_argument_validation() {
    for options in [
        &["--uid-range", "1001-1000"][..],
        &["--uid-range", "all", "--uid", "1000"],
        &["--uid-range", "all", "--uid-excluded", "0-0"],
        &["--uid-range", "0-999", "--uid-excluded", "1000-1000"],
        &["--uid-excluded", "1000-1000"],
    ] {
        assert!(
            command(&[&["rule", "add", "/v", "/r"][..], options].concat()).is_err(),
            "{options:?}"
        );
    }
}

#[test]
fn all_legacy_aliases_match_standard_commands() {
    for (aliases, canonical, tail) in [
        (&["add", "a"][..], &["rule", "add"][..], &["/v", "/r"][..]),
        (&["del", "d"][..], &["rule", "del"][..], &["/v"][..]),
        (
            &["whiteout", "w"][..],
            &["rule", "add", "--whiteout"][..],
            &["/v"][..],
        ),
        (&["block", "b"][..], &["uid", "add"][..], &["10001"][..]),
        (&["unblock", "u"][..], &["uid", "del"][..], &["10001"][..]),
        (&["list", "l"][..], &["rule", "list"][..], &[][..]),
        (&["version", "v", "-v"][..], &["version"][..], &[][..]),
    ] {
        for alias in aliases {
            assert_eq!(
                command(&[&[*alias], tail].concat()).unwrap(),
                command(&[canonical, tail].concat()).unwrap(),
                "{alias}"
            );
        }
    }
    assert_eq!(
        command(&["l", "uid", "json"]).unwrap(),
        command(&["uid", "list", "--json"]).unwrap()
    );
    assert_eq!(
        command(&["list", "uid"]).unwrap(),
        command(&["uid", "list"]).unwrap()
    );
}

#[test]
fn batch_add_normalizes_paths_and_carries_requested_uid() {
    let parsed = command(&[
        "rule",
        "add",
        "--uid",
        "10234",
        "a/../v",
        "./real",
        "/other/",
        "/source//x",
        "--json",
    ])
    .unwrap();
    assert_eq!(
        parsed,
        Command {
            json: true,
            operation: Operation::Mutate(Mutation::Add {
                scope: 10234.into(),
                rules: vec![
                    EncodedRule {
                        flags: 0,
                        virtual_path: b"/work/v".to_vec(),
                        real_path: b"/work/real".to_vec()
                    },
                    EncodedRule {
                        flags: 0,
                        virtual_path: b"/other".to_vec(),
                        real_path: b"/source/x".to_vec()
                    },
                ]
            })
        }
    );
}

#[test]
fn whiteout_and_opaque_are_batched_without_real_paths() {
    for (flag, expected) in [
        ("--whiteout", protocol::FLAG_WHITEOUT),
        ("--opaque", protocol::FLAG_OPAQUE),
    ] {
        let parsed = command(&["rule", "add", flag, "/a", "/b", "--uid=44"]).unwrap();
        let Operation::Mutate(Mutation::Add { rules, scope }) = parsed.operation else {
            panic!("wrong operation")
        };
        assert_eq!(scope, 44.into());
        assert_eq!(rules.len(), 2);
        assert!(
            rules
                .iter()
                .all(|r| r.flags == expected && r.real_path.is_empty())
        );
    }
}

#[test]
fn clear_requires_explicit_scope_and_confirmation() {
    for bad in [
        vec!["clear"],
        vec!["clear", "--yes"],
        vec!["clear", "typo", "--yes"],
        vec!["clear", "all"],
        vec!["rule", "clear"],
        vec!["uid", "clear"],
        vec!["clear", "all", "--yes", "--uid", "10"],
    ] {
        assert_eq!(command(&bad).unwrap_err().exit_code(), 2, "{bad:?}");
    }
    for (args, scope) in [
        (vec!["clear", "rules", "--yes"], ClearScope::Rules),
        (vec!["rule", "clear", "--yes"], ClearScope::Rules),
        (vec!["clear", "uid", "--yes"], ClearScope::Uids),
        (vec!["uid", "clear", "--yes"], ClearScope::Uids),
        (vec!["clear", "all", "--yes"], ClearScope::All),
    ] {
        assert_eq!(
            command(&args).unwrap().operation,
            Operation::Mutate(Mutation::Clear(scope))
        );
    }
}

#[test]
fn invalid_arguments_fail_before_contacting_provider() {
    for args in [
        vec!["rule"],
        vec!["rule", "missing"],
        vec!["rule", "add"],
        vec!["rule", "add", "/a", "/b", "/odd"],
        vec!["rule", "del"],
        vec!["uid", "add"],
        vec!["uid", "add", "42", "invalid"],
        vec!["uid", "add", "-1"],
        vec!["uid", "add", "+1"],
        vec!["uid", "add", "4294967296"],
        vec!["uid", "add", ""],
        vec!["rule", "add", "--whiteout", "--opaque", "/a"],
        vec!["rule", "add", "/a", "/b", "--uid"],
        vec!["rule", "add", "/a", "/b", "--uid", "1", "--uid=2"],
        vec!["rule", "list", "--uid", "1"],
        vec!["rule", "list", "extra"],
        vec!["rule", "del", "/a", "--whiteout"],
        vec!["version", "junk"],
        vec!["rule", "add", "", "/b"],
        vec!["rule", "add", "/a\0x", "/b"],
        vec!["uid", "del", "10", "--save"],
        vec!["unload"],
    ] {
        let owned: Vec<_> = args.iter().map(|arg| (*arg).to_owned()).collect();
        assert_eq!(handle(&owned).unwrap_err().exit_code(), 2, "{args:?}");
    }
}

#[test]
fn long_records_reach_provider_negotiation_but_oversized_paths_fail_early() {
    let long = format!("/{}", "x".repeat(239)).repeat(17);
    assert!(command(&["rule", "add", "/v", "/r", &long, "/source"]).is_ok());
    assert!(command(&["rule", "del", &long]).is_ok());

    let path = format!("/{}", "x".repeat(4095));
    assert_eq!(
        command(&["rule", "add", "/v", "/r", &path, "/source"])
            .unwrap_err()
            .exit_code(),
        2
    );
    assert_eq!(command(&["rule", "del", &path]).unwrap_err().exit_code(), 2);
    assert_eq!(
        normalize_path(&format!("/{}", "x".repeat(4095)), Path::new("/work"))
            .unwrap_err()
            .exit_code(),
        2
    );
}

#[test]
fn option_terminator_and_literal_json_remain_paths() {
    let parsed = command(&["a", "--", "--json", "json"]).unwrap();
    assert!(!parsed.json);
    let Operation::Mutate(Mutation::Add { rules, .. }) = parsed.operation else {
        panic!("wrong operation")
    };
    assert_eq!(rules[0].virtual_path, b"/work/--json");
    assert_eq!(rules[0].real_path, b"/work/json");
    assert!(!command(&["a", "json", "/source"]).unwrap().json);
    assert_eq!(command(&["l", "--", "json"]).unwrap_err().exit_code(), 2);
}

#[test]
fn uid_boundary_values_and_duplicates_are_handled() {
    assert_eq!(
        command(&["uid", "add", "4294967295", "0", "01", "1"])
            .unwrap()
            .operation,
        Operation::Mutate(Mutation::AddUids(vec![0, 1, u32::MAX]))
    );
    assert_eq!(
        command(&["d", "/a", "/b", "--uid=0"]).unwrap().operation,
        Operation::Mutate(Mutation::Delete {
            paths: vec![b"/a".to_vec(), b"/b".to_vec()],
            scope: 0.into()
        })
    );
}

#[test]
fn help_and_load_are_distinct_from_plain_pipeline_entrypoint() {
    assert_eq!(command(&[]).unwrap().operation, Operation::Help);
    for args in [
        vec!["help"],
        vec!["--help"],
        vec!["rule", "--help"],
        vec!["rule", "add", "--help"],
        vec!["clear", "--help"],
    ] {
        assert_eq!(command(&args).unwrap().operation, Operation::Help);
    }
    assert_eq!(
        command(&["load", "--json"]).unwrap(),
        Command {
            operation: Operation::Load,
            json: true
        }
    );
    assert_eq!(Error::msg("runtime failure").exit_code(), 1);
}

#[test]
fn normalized_virtual_path_does_not_need_to_exist() {
    assert_eq!(
        normalize_path("/missing/../new//path/", Path::new("/work")).unwrap(),
        b"/new/path"
    );
    assert_eq!(
        normalize_path("../../x", Path::new("/work")).unwrap(),
        b"/x"
    );
    assert!(normalize_path("relative", Path::new("")).is_err());
    assert_eq!(
        normalize_path("/absolute", Path::new("")).unwrap(),
        b"/absolute"
    );
}

#[test]
fn rule_json_escapes_paths_and_exposes_hm_flags() {
    let row = ListedRule {
        flags: protocol::FLAG_OPAQUE | protocol::FLAG_VIRTUAL_DIR | 1,
        scope: 12.into(),
        virtual_path: "/a\"\n\\b".into(),
        real_path: String::new(),
    };
    let output = rules_json(std::slice::from_ref(&row)).unwrap();
    let json: serde_json::Value = serde_json::from_str(&output).unwrap();
    assert_eq!(json[0]["virtual_path"], row.virtual_path);
    assert_eq!(json[0]["uid"], 12);
    assert_eq!(json[0]["opaque"], true);
    assert_eq!(json[0]["virtual_dir"], true);
    assert_eq!(json[0]["whiteout"], false);
    assert!(rules_text(&[row]).contains("opaque directory"));
    assert_eq!(rules_json(&[]).unwrap(), "[]");
}

#[test]
fn rule_list_exposes_nomount_range_and_exclusion() {
    let rows = [ListedRule {
        flags: 0,
        scope: UidScope::new(0, u32::MAX, 1000, 1000),
        virtual_path: "/base.apk".into(),
        real_path: "/patched.apk".into(),
    }];
    let json: serde_json::Value = serde_json::from_str(&rules_json(&rows).unwrap()).unwrap();
    assert_eq!(json[0]["uid"], 0);
    assert_eq!(json[0]["uid_end"], u32::MAX);
    assert_eq!(json[0]["deny_start"], 1000);
    assert_eq!(json[0]["deny_end"], 1000);
    assert!(rules_text(&rows).contains("excl 1000-1000"));
}

#[test]
fn guard_reports_without_arguments_and_requires_yes_to_clear() {
    assert_eq!(
        command(&["guard"]).unwrap(),
        Command {
            operation: Operation::Guard { clear: false },
            json: false,
        }
    );
    assert_eq!(
        command(&["guard", "--json"]).unwrap(),
        Command {
            operation: Operation::Guard { clear: false },
            json: true,
        }
    );
    assert_eq!(
        command(&["guard", "clear", "--yes"]).unwrap(),
        Command {
            operation: Operation::Guard { clear: true },
            json: false,
        }
    );
    assert_eq!(
        command(&["guard", "clear", "--yes", "--json"]).unwrap(),
        Command {
            operation: Operation::Guard { clear: true },
            json: true,
        }
    );
    assert_eq!(command(&["guard", "clear"]).unwrap_err().exit_code(), 2);
    assert_eq!(
        command(&["guard", "clear", "--yes", "extra"])
            .unwrap_err()
            .exit_code(),
        2
    );
    assert_eq!(command(&["guard", "reset"]).unwrap_err().exit_code(), 2);
    assert_eq!(command(&["guard", "--yes"]).unwrap_err().exit_code(), 2);
}

#[test]
fn guard_usage_never_reaches_the_provider() {
    for args in [
        vec!["guard", "clear"],
        vec!["guard", "clear", "--yes", "extra"],
        vec!["guard", "reset"],
        vec!["guard", "clear", "--yes", "--json", "extra"],
    ] {
        let err = handle(&args.iter().map(|s| (*s).to_owned()).collect::<Vec<_>>())
            .err()
            .unwrap_or_else(|| panic!("{args:?} must be rejected"));
        assert_eq!(err.exit_code(), 2, "{args:?}");
    }
}

#[test]
fn guard_output_shape_is_stable() {
    let state = VfsGuardState {
        name: "rules",
        path: "/data/adb/hybrid-mount/vfs_boot_guard",
        verdict: "foreign",
        contents: Some("version=6.2.2\nsource=boot\n".into()),
    };
    let json: serde_json::Value =
        serde_json::from_str(&guard_json(std::slice::from_ref(&state), &[]).unwrap()).unwrap();
    assert_eq!(json["guards"][0]["name"], "rules");
    assert_eq!(json["guards"][0]["verdict"], "foreign");
    assert!(json.get("cleared").is_none());
    let cleared = guard_json(
        std::slice::from_ref(&state),
        &["/data/adb/hybrid-mount/vfs_boot_guard"],
    )
    .unwrap();
    let json: serde_json::Value = serde_json::from_str(&cleared).unwrap();
    assert_eq!(json["cleared"][0], "/data/adb/hybrid-mount/vfs_boot_guard");
    let text = guard_text(std::slice::from_ref(&state), &["/a", "/b"]);
    assert!(text.starts_with("cleared /a\ncleared /b\n"));
    assert!(text.contains("rules guard: /data/adb/hybrid-mount/vfs_boot_guard (foreign)"));
    assert!(text.contains("  version=6.2.2\n"));
    assert_eq!(
        guard_text(
            &[VfsGuardState {
                name: "lkm",
                path: "/data/adb/hybrid-mount/vfs_lkm_boot_guard",
                verdict: "absent",
                contents: None,
            }],
            &[]
        ),
        "lkm guard: /data/adb/hybrid-mount/vfs_lkm_boot_guard (absent)\n"
    );
}

#[test]
fn doctor_json_remains_compatible_and_text_contains_errors() {
    let mut report = doctor::summarize(
        None,
        doctor::ModulePresence::NotPresent,
        Ok((Vec::new(), Vec::new())),
    );
    report.probe_error = Some("probe denied".into());
    let text = doctor_text(&report);
    assert!(text.contains("probe denied"));
    assert!(text.contains("NotPresent"));
    let json = serde_json::to_value(&report).unwrap();
    assert_eq!(json["key_type"], "hybridmount");
    assert_eq!(json["responds"], false);
}

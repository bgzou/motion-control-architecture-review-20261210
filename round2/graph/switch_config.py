#!/usr/bin/env python3
"""Generate the Action Switch configuration from Action_Design.xlsx.

This is the full runtime projection: all 88 explicit Routes + 1 REC-05
hardware contract, 36 ActionSpecs, 7 Profiles, 209 GuardSets, 5 RecoveryRules
and 98 audit expansions. Everything is emitted as `runtime_enabled: false`.
Standard library only; imported by build.py when --emit-switch-config is used.
"""
from __future__ import annotations

import json
import re
from pathlib import Path

FORM_MAP = {
    "四轮足": "quad",
    "双轮足": "biped",
    "四轮足→双轮足": "transition_quad_to_biped",
    "双轮足→四轮足": "transition_biped_to_quad",
    "双轮足（仅上肢非承载关节，按验证范围开放）": "biped",
    "四轮足→双轮足中": "transition_quad_to_biped",
    "双轮足→四轮足中": "transition_biped_to_quad",
    "按当前形态选择安全配置": "multi_form",
    "双轮足（仅上肢控制范围）": "biped",
    "按当前形态/硬件通道": "multi_form",
}

CALLER_MAP = {
    "大脑/运控内部": ["brain", "mc_internal"],
    "安全管理器": ["safety_manager"],
}

INITIATOR_MAP = {
    "大脑": "brain",
    "运控内部": "mc_internal",
    "安全管理器": "safety_manager",
    "安全管理器/硬件保护": "hardware_or_safety_manager",
}

KIND_MAP = {"正常": "normal", "中断": "interrupt", "异常": "exception",
            "恢复": "recovery", "复位": "reset"}

HW_EDGE = "HW_ANY_ACTIVE_TO_PASSIVE"

PENDING_METHOD = "仿真/HIL 测量后冻结"


def _s(row, key):
    v = row.get(key)
    return "" if v is None else str(v).strip()


def _b(row, key):
    return _s(row, key).lower() in ("true", "1", "yes", "是")


def _num(row, key):
    v = _s(row, key)
    if not v:
        return None
    try:
        return float(v)
    except ValueError:
        return v


def pval(unit, owner="运控团队", method=PENDING_METHOD):
    return {"value": None, "unit": unit, "status": "pending", "owner": owner,
            "validation_method": method, "evidence_ref": None}


def temporal_policy():
    return {
        "debounce_ms": pval("ms"),
        "dwell_ms": pval("ms"),
        "hysteresis": pval("signal_unit"),
        "confidence_min": pval("1"),
    }


def parse_context(text):
    """Parse 'form=BIPED; source_mode=BASE; ...' into typed context keys."""
    ctx = {}
    raw = {}
    if not text:
        return ctx
    for part in re.split(r"[;；]", text):
        if "=" not in part:
            continue
        k, v = part.split("=", 1)
        k = k.strip()
        v = v.strip().rstrip("。")
        raw[k] = v
        if k == "form":
            ctx["form"] = {"QUAD": "quad", "BIPED": "biped"}.get(v.upper(), v.lower())
        elif k == "source_mode":
            if v.upper() == "R":
                ctx["source_mode"] = None
                ctx["source_mode_raw"] = "R"
                ctx["source_mode_status"] = "unknown"
            else:
                ctx["source_mode"] = v.lower()
        elif k == "return_anchor":
            ctx["return_anchor"] = v.lower()
        elif k == "phase":
            ctx["phase"] = v
        elif k == "resource_id":
            ctx["resource_id"] = v
        elif k == "skill_id":
            ctx["skill_id"] = v
        elif k == "recovery_anchor":
            ctx["recovery_choice"] = "recovery_target"
            ctx["recovery_anchor_raw"] = v
        elif k == "recovery_choice":
            ctx["recovery_choice"] = v.lower()
        else:
            ctx.setdefault("unmapped", {})[k] = v
    return ctx


def _action_ids_from_text(text, action_ids):
    found = []
    for token in re.findall(r"\b[A-Z][A-Z0-9_]{2,}\b", text or ""):
        if token in action_ids and token not in found:
            found.append(token)
    return found


def scope_refs_for(aid, group):
    if aid == "QUAD_ACTION_PLAYBACK":
        return ["SCOPE_QUAD_ACTION_RESOURCE"]
    if aid == "Q2B_TRANSITION":
        return ["SCOPE_QUAD_TRANSITION"]
    if aid == "B2Q_TRANSITION":
        return ["SCOPE_BIPED_TRANSITION"]
    if group == "四足移动":
        return ["SCOPE_QUAD_MOVING"]
    if group in ("四足姿态", "四足姿态过渡"):
        return ["SCOPE_QUAD_POSE"]
    if aid in ("BIPED_RL_BALANCE_BASE", "BIPED_HAND_GUIDED",
               "BIPED_BALANCE_CSV_OVERLAY", "BIPED_CAMERA_MOVE",
               "UPPER_BODY_RETURN_HOME_PD",
               "BIPED_UPPER_BODY_COMPLIANT_HOLD", "TEACH_DRAG"):
        return ["SCOPE_BIPED_BASE_BALANCE", "SCOPE_BIPED_UPPER_BODY"]
    if aid == "BIPED_FULL_BODY_RL":
        return ["SCOPE_BIPED_FULLBODY"]
    if aid in ("BIPED_FULLBODY_PREPARE_PD", "BIPED_FULLBODY_TO_BALANCE",
               "BIPED_FULLBODY_ABORT_TO_BALANCE"):
        return ["SCOPE_BIPED_FULLBODY"]
    if aid == "PASSIVE_OUTPUT":
        return ["SCOPE_HARDWARE_OUTPUTS"]
    if aid == "DAMPING_SAFE":
        return ["SCOPE_SAFETY_CONTROLLED_CHANNELS"]
    if group == "异常恢复与安全":
        return ["SCOPE_SAFETY_CONTROLLED_CHANNELS"]
    return ["SCOPE_PENDING"]


def _is_overlay(aid):
    return aid in ("BIPED_HAND_GUIDED", "BIPED_BALANCE_CSV_OVERLAY",
                   "BIPED_CAMERA_MOVE",
                   "UPPER_BODY_RETURN_HOME_PD", "BIPED_UPPER_BODY_COMPLIANT_HOLD",
                   "TEACH_DRAG")


def _interruptibility(text):
    if text.startswith("是"):
        mode = "user_interruptible"
    elif "按资源声明" in text:
        mode = "resource_declared"
    else:
        mode = "not_user_interruptible"
    return {"mode": mode, "source_text": text}


def _terminal_latched(aid):
    if aid == "PASSIVE_OUTPUT":
        return True, True
    if aid == "DAMPING_SAFE":
        return False, True
    return False, False


def _caller_policy(aid, text):
    allowed = CALLER_MAP.get(text)
    if allowed is None:
        raise ValueError(f"{aid}: unknown caller text {text!r}")
    out = {"allowed_initiators": allowed, "source_text": text}
    if aid == "DAMPING_SAFE":
        # Reset is requested by the upper layer; the cerebellum only executes.
        out["reset_requesters"] = ["brain"]
    return out


def _failure_policy(a, action_ids, rules):
    aid = a["Action ID"]
    text = a["失败/异常去向"]
    rule_refs = [r["rule_id"] for r in rules
                 if aid in [x.strip() for x in r["sources"].split(";") if x.strip()]]
    return {
        "source_text": text,
        "runtime_mapping_status": "pending",
        "candidate_recovery_rule_refs": rule_refs,
        "candidate_failure_action_refs": _action_ids_from_text(text, action_ids),
        "mapping_status": "pending_owner_review",
    }


def _profile_values(pid, eid, from_aid, to_aid):
    values = {}
    if pid == "DIRECT":
        values["continuity_guard_set_id"] = f"G_EDGE_{eid}"
        values["target_first_tick_timeout"] = pval("ms", "框架团队")
        values["atomic_commit_required"] = True
        values["stabilize_guard_set_id"] = f"G_{to_aid}_STABLE"
    elif pid == "GATED":
        values["wait_timeout"] = pval("ms", "框架/运控团队")
        values["target_first_tick_timeout"] = pval("ms", "框架团队")
        values["source_hold_policy"] = "keep_source_writer"
        values["stabilize_guard_set_id"] = f"G_{to_aid}_STABLE"
    elif pid == "RAMP_CMD":
        values["command_rate_limit"] = pval("m/s^2")
        values["command_acceleration_limit"] = pval("m/s^2")
        values["command_jerk_limit"] = pval("m/s^3")
        values["ramp_domain"] = "command_reference_only"
        values["target_first_tick_timeout"] = pval("ms", "框架团队")
    elif pid == "OVERLAY":
        values["base_action_id"] = "BIPED_RL_BALANCE_BASE"
        values["base_scope_ref"] = "SCOPE_BIPED_BASE_BALANCE"
        values["overlay_scope_ref"] = "SCOPE_BIPED_UPPER_BODY"
        values["scope_non_overlap_guard_set_id"] = "G_PROFILE_OVERLAY"
        values["overlay_first_tick_timeout"] = pval("ms", "框架团队")
        # 回到平衡基座本身时保留基座 writer；回到其它锚点则需回位。
        values["release_policy"] = ("release_overlay_keep_base"
                                    if to_aid == "BIPED_RL_BALANCE_BASE"
                                    else "return_to_anchor")
    elif pid == "SEQUENCE":
        values["sequence_id"] = f"SEQ_{from_aid}_TO_{to_aid}"
        values["step_timeout"] = pval("ms")
        values["source_hold_until_step"] = "source_control_remains_active_until_step_handoff"
        values["abort_sequence_ref"] = None
    elif pid == "RECOVERY":
        values["recovery_rule_ref"] = "RECOVERY_SELECTION_V1"
        values["selection_policy_ref"] = "RECOVERY_SELECTION_V1"
        values["authorization_guard_set_id"] = "G_PROFILE_RECOVERY"
        values["max_attempts"] = pval("count", "安全管理器/运控团队")
        values["recovery_timeout"] = pval("ms", "安全管理器/运控团队")
    elif pid == "HARDWARE":
        values["trigger_signal_id"] = "safety.hardware_protection_active"
        values["hardware_response_ref"] = "DRIVER_DEFINED_DISABLE_ZERO_BRAKE"
        values["hardware_response_deadline"] = pval("ms", "驱动/安全团队")
        values["software_admission_bypass"] = True
    else:
        raise ValueError(f"unknown profile {pid}")
    return values


def build_config(book, data):
    actions = data["actions"]
    action_ids = {a["Action ID"] for a in actions}
    rules = data["rules"]
    rule_ids = [r["rule_id"] for r in rules]

    guards_rows = {r["guard_set_id"]: r for r in book.get("Guards", [])}
    signals_rows = {r["signal_id"]: r for r in book.get("Signals", [])}
    scopes_rows = {r["scope_ref"]: r for r in book.get("Scopes", [])}
    params_by_profile = {}
    for r in book.get("ProfileParams", []):
        params_by_profile.setdefault(r["profile_id"], []).append(r)

    # ---- signals ----
    signals = []
    for r in book.get("Signals", []):
        signals.append({
            "signal_id": _s(r, "signal_id"),
            "value_type": _s(r, "value_type"),
            "unit": _s(r, "unit") or None,
            "frame": _s(r, "frame") or None,
            "source": _s(r, "source") or None,
            "nominal_rate_hz": _num(r, "nominal_rate_hz"),
            "freshness_ms": _num(r, "freshness_ms"),
            "missing_policy": _s(r, "missing_policy") or "fail_closed",
            "status": _s(r, "status") or "pending",
            "owner": _s(r, "owner"),
            "evidence_ref": _s(r, "evidence_ref") or None,
            "description": _s(r, "description"),
        })

    # ---- guards ----
    guards = []
    for gid, r in guards_rows.items():
        expr_raw = _s(r, "expression_json")
        expr = json.loads(expr_raw) if expr_raw else None
        guards.append({
            "guard_set_id": gid,
            "description": _s(r, "description"),
            "expression": expr,
            "status": _s(r, "status") or "pending",
            "owner": _s(r, "owner"),
            "validation_method": _s(r, "validation_method"),
            "source_ref": _s(r, "source_ref") or None,
            "unknown_policy": _s(r, "unknown_policy") or "fail_closed",
            "temporal_policy": temporal_policy(),
        })
    guards.sort(key=lambda g: g["guard_set_id"])

    # ---- scopes ----
    scopes = []
    for ref, r in scopes_rows.items():
        scopes.append({
            "scope_ref": ref,
            "form_scope": _s(r, "form_scope"),
            "display_name": _s(r, "display_name"),
            "members": json.loads(_s(r, "members_json") or "[]"),
            "source_of_truth": _s(r, "source_of_truth"),
            "status": _s(r, "status") or "pending",
            "owner": _s(r, "owner"),
        })
    scopes.sort(key=lambda s: s["scope_ref"])

    # ---- actions ----
    action_specs = []
    ownership_specs = []
    for a in actions:
        aid = a["Action ID"]
        form_scope = FORM_MAP.get(a["适用形态"])
        if not form_scope:
            raise ValueError(f"{aid}: unmapped form {a['适用形态']!r}")
        terminal, latched = _terminal_latched(aid)
        refs = scope_refs_for(aid, a["分组"])
        action_specs.append({
            "action_id": aid,
            "display_name": a["Action/动作"],
            "category": a["类别"],
            "priority": a["优先级"],
            "form_scope": form_scope,
            "control_mode": a["控制方式"],
            "control_scope": {"scope_refs": refs,
                              "source_description": a["控制范围"]},
            "ownership_spec_id": f"OWN_{aid}",
            "entry_guard_set_id": f"G_{aid}_ENTRY",
            "exit_guard_set_id": f"G_{aid}_EXIT",
            "stable_guard_set_id": f"G_{aid}_STABLE",
            "interruptibility": _interruptibility(a["用户可中断"]),
            "interrupt_handler_ref": None,
            "failure_policy": _failure_policy(a, action_ids, rules),
            "caller_policy": _caller_policy(aid, a["调用方"]),
            "terminal": terminal,
            "latched": latched,
            "review_status": "under_review",
            "runtime_availability": "blocked",
            "parameter_refs": [],
            "parameter_refs_status": "pending",
            "source_metadata": {
                "source_file": "Action_Design.xlsx/Actions",
                "source_action_id": aid,
                "source_group": a["分组"],
                "source_requirement_refs": a["关联需求"],
                "source_recommended_switching": a["推荐切换方式"],
                "source_notes": a["备注"],
                "source_origin": a["来源"],
                "source_key_parameters": a["关键参数（需求清单 V0.83）"],
                "key_parameters_mapping_status": "原文保留；parameter_refs 待结构化",
                "repository_cross_check": "v1.4 baseline",
                "source_interrupt_handling_text": a["中断处理（仅可中断项填写）"] or None,
            },
        })
        ownership_specs.append({
            "ownership_spec_id": f"OWN_{aid}",
            "action_id": aid,
            "scope_refs": refs,
            "ownership_mode": "overlay" if _is_overlay(aid) else "exclusive",
            "base_action_id": "BIPED_RL_BALANCE_BASE" if _is_overlay(aid) else None,
            "overlay_scope_ref": "SCOPE_BIPED_UPPER_BODY" if _is_overlay(aid) else None,
            "epoch_required": True,
            "status": "pending",
        })

    # ---- profiles ----
    profiles = []
    for p in data["profiles"]:
        pid = p["profile_id"]
        params = params_by_profile.get(pid, [])
        if not params:
            raise ValueError(f"{pid}: no ProfileParams rows")
        schema = []
        for r in params:
            item = {
                "name": _s(r, "param_name"),
                "type": _s(r, "param_type"),
                "required": _b(r, "required"),
                "safety_critical": _b(r, "safety_critical"),
            }
            if _s(r, "unit"):
                item["unit"] = _s(r, "unit")
            if _s(r, "fixed_value"):
                fv = _s(r, "fixed_value")
                item["fixed"] = True if fv.lower() in ("true", "false") else fv
            schema.append(item)
        profiles.append({
            "profile_id": pid,
            "display_name": p["name"],
            "operation": p["operation"],
            "parameter_schema": schema,
            "constraints": p["constraints"],
            "precondition_guard_set_id": f"G_PROFILE_{pid}",
            "status": "under_review",
            "runtime_enabled": False,
        })

    # ---- transitions ----
    edge_rows = {r["edge_id"]: r for r in book["Routes"]}
    all_edge_ids = [r["edge_id"] for r in book["Routes"]] + [HW_EDGE]
    transitions = []
    for eid in all_edge_ids:
        if eid == HW_EDGE:
            transitions.append({
                "edge_id": eid,
                "from_action_id": "ANY_ACTIVE_ACTION",
                "from_is_selector": True,
                "source_selector": "REC-05",
                "to_action_id": "PASSIVE_OUTPUT",
                "event": {"event_id": "EV_HW_PROTECTION",
                          "display_name": "独立硬件保护触发"},
                "kind": "exception",
                "initiator": "hardware_or_safety_manager",
                "source_exit": {"mode": "hardware_bypass",
                                "reason_code": "HARDWARE_PROTECTION",
                                "authorization_ref": "HardwareSafetyChain"},
                "target_entry": {"mode": "hardware_target",
                                 "target_action_id": "PASSIVE_OUTPUT"},
                "edge_guard": {"guard_set_id": "G_EDGE_HW_ANY_ACTIVE_TO_PASSIVE"},
                "profile": {"profile_id": "HARDWARE",
                            "parameter_values": _profile_values("HARDWARE", eid, "ANY", "PASSIVE_OUTPUT"),
                            "precondition_guard_set_id": "G_PROFILE_HARDWARE"},
                "timeouts": {
                    "wait_timeout": pval("ms", "安全/框架团队"),
                    "asset_timeout": pval("ms", "安全/框架团队"),
                    "target_first_tick_timeout": pval("ms", "安全/框架团队"),
                    "handoff_timeout": pval("ms", "安全/框架团队"),
                    "stabilize_timeout": pval("ms", "安全/框架团队"),
                    "total_timeout": pval("ms", "安全/框架团队"),
                },
                "rejection_policy": {"action": "not_applicable",
                                     "source_output": "hardware_safety_chain",
                                     "reason": "硬件保护不等待普通准入"},
                "failure_policy": {"before_handoff": "hardware_safety_chain",
                                   "after_handoff": "hardware_safety_chain",
                                   "max_implicit_retries": 0,
                                   "blind_source_rollback": False,
                                   "recovery_rule_refs": ["REC-05"]},
                "context": {},
                "review_status": "under_review",
                "runtime_enabled": False,
                "source_metadata": {"source_file": "RecoveryRules.csv",
                                    "source_rule_id": "REC-05",
                                    "source_kind": "异常",
                                    "source_context": "硬件保护不是普通 Action 可调度路径"},
            })
            continue

        r = edge_rows[eid]
        profile_id = r["profile_id"]
        if profile_id not in [p["profile_id"] for p in profiles]:
            raise ValueError(f"{eid}: invalid profile {profile_id!r}")
        kind = KIND_MAP.get(r["kind"])
        if not kind:
            raise ValueError(f"{eid}: unknown kind {r['kind']!r}")
        initiator = INITIATOR_MAP.get(r["initiator"])
        if not initiator:
            raise ValueError(f"{eid}: unknown initiator {r['initiator']!r}")

        reset = kind == "reset"
        if reset:
            # 上层发起复位；运控只执行。安全授权独立。
            initiator = "brain"

        source_exit_text = r["source_exit"]
        if source_exit_text.startswith("N/A"):
            if reset:
                source_exit = {"mode": "reset_bypass",
                               "reason_code": "SAFETY_OR_RESET_BYPASS",
                               "authorization_ref": "SafetyManager"}
            else:
                source_exit = {"mode": "safety_bypass",
                               "reason_code": "SAFETY_TAKEOVER",
                               "authorization_ref": "SafetyManager"}
        else:
            source_exit = {"mode": "guarded_exit",
                           "guard_set_id": f"G_{r['from']}_EXIT"}

        context = parse_context(r["context"])
        transitions.append({
            "edge_id": eid,
            "from_action_id": r["from"],
            "to_action_id": r["to"],
            "event": {"event_id": f"EV_{eid}", "display_name": r["event"]},
            "kind": kind,
            "initiator": initiator,
            "source_exit": source_exit,
            "target_entry": {"mode": "target_entry_guard",
                             "guard_set_id": f"G_{r['to']}_ENTRY"},
            "edge_guard": {"guard_set_id": f"G_EDGE_{eid}"},
            "profile": {"profile_id": profile_id,
                        "parameter_values": _profile_values(profile_id, eid, r["from"], r["to"]),
                        "precondition_guard_set_id": f"G_PROFILE_{profile_id}"},
            "timeouts": {
                "wait_timeout": pval("ms", "框架/运控团队"),
                "asset_timeout": pval("ms", "框架/运控团队"),
                "target_first_tick_timeout": pval("ms", "框架/运控团队"),
                "handoff_timeout": pval("ms", "框架/运控团队"),
                "stabilize_timeout": pval("ms", "框架/运控团队"),
                "total_timeout": pval("ms", "框架/运控团队"),
            },
            "rejection_policy": {"action": "reject_or_wait",
                                 "source_output": "keep_source_writer_if_trusted",
                                 "reason": r["rejection"]},
            "failure_policy": {
                "before_handoff": "keep_source_writer_if_trusted_else_safety_takeover",
                "after_handoff": "reclassify_snapshot_and_select_recovery_rule",
                "max_implicit_retries": 0,
                "blind_source_rollback": False,
                "recovery_rule_refs": [x for x in rule_ids
                                       if r["from"] in [s.strip() for s in
                                                        next(rr["sources"] for rr in rules
                                                             if rr["rule_id"] == x).split(";")]],
            },
            "context": context,
            "review_status": "under_review",
            "runtime_enabled": False,
            "source_metadata": {
                "source_file": "Action_Design.xlsx/Routes",
                "source_edge_id": eid,
                "source_ref": r["source"],
                "source_kind": r["kind"],
                "source_context": r["context"],
                "source_edge_guard": r["edge_guard"],
                "source_timeout": r["timeout"],
                "reset_policy": ("upper_layer_request; safety_manager_authorization; mc_executes_only"
                                 if reset else None),
            },
        })

    # ---- recovery rules ----
    recovery_rules = []
    meta = {
        "REC-01": ("recovery_general", "general_upright"),
        "REC-02": ("recovery_state", "state_specific"),
        "REC-03": ("recovery_phase", "transition_specific"),
        "REC-04": ("safety_takeover", "state_specific"),
        "REC-05": ("hardware_override", "transition_specific"),
    }
    for r in rules:
        rid = r["rule_id"]
        prec, spec = meta[rid]
        recovery_rules.append({
            "rule_id": rid,
            "source_action_ids": [s.strip() for s in r["sources"].split(";") if s.strip()],
            "target_action_id": r["to"],
            "event": {"event_id": f"EV_{rid}", "display_name": r["event"]},
            "guard_set_id": f"G_{rid}",
            "profile_id": r["profile_id"],
            "precedence_class": prec,
            "specificity_class": spec,
            "exclusive_group": "ONE_RECOVERY_TARGET_PER_TRANSITION_INSTANCE",
            "decision_lock": True,
            "context_requirements": {"required_keys": []},
            "review_status": "under_review",
            "runtime_enabled": False,
            "source_metadata": {"source_file": "Action_Design.xlsx/RecoveryRules",
                                "source_rule_id": rid,
                                "source_guard_text": r["guard"]},
        })

    # ---- static contracts ----
    contexts = {
        "keys": [
            {"key": "form", "type": "enum", "values": ["quad", "biped",
             "transition_quad_to_biped", "transition_biped_to_quad"], "wildcard_allowed": False},
            {"key": "source_mode", "type": "enum",
             "values": ["rolling", "stepping", "base", "hand_guided"], "wildcard_allowed": False},
            {"key": "return_anchor", "type": "enum", "values": ["hand", "base", "st"], "wildcard_allowed": False},
            {"key": "phase", "type": "enum", "values": None, "status": "pending", "wildcard_allowed": False},
            {"key": "recovery_choice", "type": "enum",
             "values": ["source_abort", "target_complete", "recovery_target"], "wildcard_allowed": False},
            {"key": "resource_id", "type": "string", "wildcard_allowed": False},
            {"key": "skill_id", "type": "string", "wildcard_allowed": False},
            {"key": "hardware_scope_ref", "type": "ScopeRef", "wildcard_allowed": False},
        ],
        "matching_policy": {"default": "exact_match", "wildcards": "forbidden_in_v1",
                            "missing_required_key": "reject", "unknown_enum": "reject_and_preserve_raw"},
        "known_source_ambiguity": [
            {"edge_id": "E003", "key": "source_mode", "source_raw": "R",
             "normalized_value": None, "status": "UNKNOWN",
             "reason": "源 Routes.csv 只写 R，仓库未定义其枚举含义；不得擅自映射。"}
        ],
    }
    status_events = {
        "statuses": ["idle", "requested", "accepted", "planned", "waiting", "admitted",
                     "source_exit_ready", "handoff_committed", "entered", "stabilizing",
                     "running", "completed", "failed", "aborted", "rejected", "degraded"],
        "switch_ready": {
            "definition": "目标稳定且允许接受下一个普通请求；不等于动作完成或安全。",
            "requires": ["target stable_guard passed", "ownership/writer map consistent",
                         "no unfinished transition", "no safety latch", "no safety-critical pending"],
        },
        "event_fields": {
            "edge_id": "string", "transition_instance_id": "string", "phase": "string",
            "gate": "string", "result": "string", "reason_code": "string",
            "elapsed_ms": "number", "writer_map_ref": "string", "epoch": "integer",
            "selected_recovery_rule": "string", "switch_ready": "boolean",
        },
        "publish_policy": {"frequency_hz": None, "status": "pending",
                           "note": "具体频率由框架决定；事件变化必须发布。"},
    }

    config = {
        "index": {
            "document_type": "index",
            "schema_version": "1.0",
            "config_version": "0.4.0-camera-move",
            "release_state": "all_edges_blocked_not_runtime_loadable",
            "source_snapshot": {
                "workbook": "Action_Design.xlsx",
                "baseline": "v1.4-requirement-params",
                "counts": {"actions": len(actions), "explicit_routes": len(book["Routes"]),
                           "candidate_edges": 186, "profiles": len(profiles),
                           "recovery_rules": len(recovery_rules)},
            },
            "files": ["index.yaml", "signals.yaml", "contexts.yaml", "guards.yaml",
                      "scopes.yaml", "actions.yaml", "profiles.yaml", "transitions.yaml",
                      "recovery_rules.yaml", "ownership.yaml", "status_events.yaml"],
            "review_page": "Action_Switch_Review.html",
            "load_order": ["schema/config version check", "signals", "contexts",
                           "guards", "scopes/ownership", "actions", "profiles",
                           "transitions", "recovery_rules", "cross-file validation", "release gate"],
            "runtime_policy": {"all_actions_blocked": True, "all_transitions_blocked": True,
                               "all_recovery_rules_blocked": True,
                               "reason": "all explicit edges compiled: 88 + 1 hardware contract; 所有对象 under_review；阈值/Scope/Hook 未冻结"},
            "counts": {"actions": len(action_specs), "transitions": len(transitions),
                       "explicit_transitions": len(book["Routes"]), "hardware_contracts": 1,
                       "profiles": len(profiles), "signals": len(signals),
                       "guard_sets": len(guards), "scopes": len(scopes),
                       "ownership_specs": len(ownership_specs),
                       "recovery_rules": len(recovery_rules)},
        },
        "signals": {"document_type": "signals", "schema_version": "1.0", "signals": signals},
        "contexts": {"document_type": "contexts", "schema_version": "1.0", **contexts},
        "guards": {"document_type": "guards", "schema_version": "1.0", "guard_sets": guards},
        "scopes": {"document_type": "scopes", "schema_version": "1.0", "scopes": scopes},
        "actions": {"document_type": "actions", "schema_version": "1.0",
                    "config_version": "0.4.0-camera-move", "actions": action_specs},
        "profiles": {"document_type": "profiles", "schema_version": "1.0", "profiles": profiles},
        "transitions": {"document_type": "transitions", "schema_version": "1.0",
                        "config_version": "0.4.0-camera-move", "transitions": transitions},
        "recovery_rules": {"document_type": "recovery_rules", "schema_version": "1.0",
                           "rules": recovery_rules,
                           "runtime_selection": {
                               "precedence_order": ["hardware_override", "safety_takeover", "recovery"],
                               "specificity_order": ["transition_specific", "state_specific", "general_upright"],
                               "explicit_edge_precedence": "explicit edge before public rule at same precedence/specificity",
                               "higher_precedence_unknown": "block lower precedence; reclassify or hardware escalate",
                               "tie": "never select by file order; reclassify and escalate",
                               "decision_lock": True,
                               "abort_complete": "mutually exclusive; selected branch locked",
                           }},
        "ownership": {"document_type": "ownership", "schema_version": "1.0",
                      "scopes": scopes, "ownership_specs": ownership_specs},
        "status_events": {"document_type": "status_events", "schema_version": "1.0", **status_events},
    }
    return config


def validate(config, expected_transitions):
    errors = []
    actions = {a["action_id"]: a for a in config["actions"]["actions"]}
    profiles = {p["profile_id"] for p in config["profiles"]["profiles"]}
    guards = {g["guard_set_id"]: g for g in config["guards"]["guard_sets"]}
    signals = {s["signal_id"] for s in config["signals"]["signals"]}
    scopes = {s["scope_ref"] for s in config["scopes"]["scopes"]}
    rules = {r["rule_id"]: r for r in config["recovery_rules"]["rules"]}
    transitions = config["transitions"]["transitions"]

    if len(transitions) != expected_transitions:
        errors.append(f"expected {expected_transitions} transitions "
                      f"(all explicit routes + 1 hardware contract), got {len(transitions)}")

    for t in transitions:
        eid = t["edge_id"]
        if not t.get("from_is_selector") and t["from_action_id"] not in actions:
            errors.append(f"{eid}: unknown from {t['from_action_id']}")
        if t["to_action_id"] not in actions:
            errors.append(f"{eid}: unknown to {t['to_action_id']}")
        if t["profile"]["profile_id"] not in profiles:
            errors.append(f"{eid}: unknown profile {t['profile']['profile_id']}")
        gid = t["edge_guard"]["guard_set_id"]
        if gid not in guards:
            errors.append(f"{eid}: missing edge guard {gid}")
        se = t["source_exit"]
        if se.get("mode") == "guarded_exit" and se.get("guard_set_id") not in guards:
            errors.append(f"{eid}: missing source exit guard {se.get('guard_set_id')}")
        te = t["target_entry"]
        if te.get("mode") == "target_entry_guard" and te.get("guard_set_id") not in guards:
            errors.append(f"{eid}: missing target entry guard {te.get('guard_set_id')}")
        if t.get("runtime_enabled"):
            errors.append(f"{eid}: runtime_enabled must be false")
        if t["kind"] == "reset":
            ctx = t.get("context") or {}
            if not ctx.get("form") or not ctx.get("return_anchor"):
                errors.append(f"{eid}: reset requires context form + return_anchor")

    if any(t["from_action_id"] == "PASSIVE_OUTPUT" for t in transitions):
        errors.append("PASSIVE_OUTPUT must not have software outgoing transitions")

    for a in actions.values():
        for ref in (a["entry_guard_set_id"], a["exit_guard_set_id"], a["stable_guard_set_id"]):
            if ref not in guards:
                errors.append(f"{a['action_id']}: missing guard {ref}")
        if a["runtime_availability"] != "blocked":
            errors.append(f"{a['action_id']}: must be blocked")
        for ref in a["control_scope"]["scope_refs"]:
            if ref not in scopes:
                errors.append(f"{a['action_id']}: unknown scope {ref}")

    for p in config["profiles"]["profiles"]:
        if p["precondition_guard_set_id"] not in guards:
            errors.append(f"{p['profile_id']}: missing precondition guard")
        if p.get("runtime_enabled"):
            errors.append(f"{p['profile_id']}: runtime_enabled must be false")

    for rid, r in rules.items():
        if r["guard_set_id"] not in guards:
            errors.append(f"{rid}: missing guard")
        if r["target_action_id"] not in actions:
            errors.append(f"{rid}: unknown target {r['target_action_id']}")
        if r.get("runtime_enabled"):
            errors.append(f"{rid}: runtime_enabled must be false")

    for gid, g in guards.items():
        expr = g.get("expression")
        if expr is None:
            continue
        stack = [expr]
        while stack:
            node = stack.pop()
            if isinstance(node, dict):
                if node.get("signal_id") and node["signal_id"] not in signals:
                    errors.append(f"{gid}: unknown signal {node['signal_id']}")
                stack.extend(node.values())
            elif isinstance(node, list):
                stack.extend(node)

    return errors


def _write(path, header, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    text = header + "\n" + json.dumps(obj, ensure_ascii=False, indent=2) + "\n"
    path.write_text(text, encoding="utf-8", newline="\n")


def emit(book, data, root):
    config = build_config(book, data)
    errors = validate(config, len(book["Routes"]) + 1)
    out = Path(root) / "action_switch"
    if errors:
        print("SWITCH CONFIG VALIDATION FAILED")
        for e in errors:
            print(" -", e)
        raise SystemExit("switch config not generated")
    header = ("# YAML 1.2 (JSON subset). Generated from Action_Design.xlsx.\n"
              "# All 88 explicit edges + REC-05 hardware contract; NOT runtime-loadable.")
    _write(out / "index.yaml", header, config["index"])
    _write(out / "signals.yaml", header, config["signals"])
    _write(out / "contexts.yaml", header, config["contexts"])
    _write(out / "guards.yaml", header, config["guards"])
    _write(out / "scopes.yaml", header, config["scopes"])
    _write(out / "actions.yaml", header, config["actions"])
    _write(out / "profiles.yaml", header, config["profiles"])
    _write(out / "transitions.yaml", header, config["transitions"])
    _write(out / "recovery_rules.yaml", header, config["recovery_rules"])
    _write(out / "ownership.yaml", header, config["ownership"])
    _write(out / "status_events.yaml", header, config["status_events"])

    # Offline review page: same data, embedded once, no CDN/network.
    tpl_path = Path(root) / "switch_review_template.html"
    tpl = tpl_path.read_text(encoding="utf-8")
    if tpl.count("__SWITCH_DATA__") != 1:
        raise SystemExit("switch_review_template.html must contain __SWITCH_DATA__ exactly once")
    payload = json.dumps(config, ensure_ascii=False).replace("<", "\\u003c").replace(">", "\\u003e").replace("&", "\\u0026")
    (Path(root) / "Action_Switch_Review.html").write_text(
        tpl.replace("__SWITCH_DATA__", payload), encoding="utf-8", newline="\n"
    )

    guards = config["guards"]["guard_sets"]
    pending_expr = sum(1 for g in guards if g.get("expression") is None)
    ast_expr = len(guards) - pending_expr
    c = config["index"]["counts"]
    audit = sum(len([s for s in r["sources"].split(";") if s.strip()]) for r in book["RecoveryRules"])
    readme = f"""# Action Switch · {c['explicit_transitions']} 显式边 + {c['hardware_contracts']} 硬件合同

Generated from `Action_Design.xlsx` by `build.py --emit-switch-config`.

- Actions: {c['actions']}
- Transitions: {c['transitions']} ({c['explicit_transitions']} explicit + {c['hardware_contracts']} REC-05 hardware contract)
- Profiles: {c['profiles']}
- Signals: {c['signals']}
- GuardSets: {len(guards)} (AST: {ast_expr}; pending expressions: {pending_expr})
- Scopes / OwnershipSpecs: {c['scopes']} / {c['ownership_specs']}
- RecoveryRules: {len(config['recovery_rules']['rules'])}; recovery audit expansion: {audit}
- Runtime enabled: 0

This is a **design review artifact**, not a runtime config. Every Action,
Transition, Profile and RecoveryRule is `under_review` / `runtime_enabled: false`.
Pending thresholds must not be replaced by 0/defaults.

Open `Action_Switch_Review.html` (offline) to review edge-by-edge: filters,
guard/AST detail, local "已看/有问题" marks and notes, JSON/CSV export.

Scope: `docs/Action_Switch_Config.md`.
"""
    (out / "README.md").write_text(readme, encoding="utf-8", newline="\n")
    print(json.dumps({
        "switch_actions": config["index"]["counts"]["actions"],
        "transitions": config["index"]["counts"]["transitions"],
        "guards": len(guards),
        "pending_guard_expressions": pending_expr,
        "runtime_enabled": 0,
    }, ensure_ascii=False))
    return config

#!/usr/bin/env python3
"""Validate the Collie Action Switch design package. Python 3.10+."""
from pathlib import Path
import json, sys, csv
import yaml
from jsonschema import Draft202012Validator

ROOT = Path(__file__).resolve().parents[1]
SCHEMA = json.loads((ROOT / "schema/action_switch.schema.json").read_text(encoding="utf-8"))
V = Draft202012Validator(SCHEMA)
errors = []

def load(rel):
    return yaml.safe_load((ROOT / rel).read_text(encoding="utf-8"))

def check(condition, message):
    if not condition:
        errors.append(message)

def schema_check(rel, obj):
    for e in V.iter_errors(obj):
        errors.append(f"SCHEMA {rel} {e.json_path}: {e.message}")

# Parse and schema-check all split config files.
for p in sorted((ROOT / "config").glob("*.yaml")):
    try:
        obj = yaml.safe_load(p.read_text(encoding="utf-8"))
        schema_check(str(p.relative_to(ROOT)), obj)
    except Exception as exc:
        errors.append(f"PARSE {p.relative_to(ROOT)}: {exc}")

bundle = load("examples/full_example.yaml")
schema_check("examples/full_example.yaml", bundle)

actions = load("config/actions.yaml")["actions"]
transitions = load("config/transitions.yaml")["transitions"]
profiles = load("config/profiles.yaml")["profiles"]
guards = load("config/guards.yaml")["guard_sets"]
signals = load("config/signals.yaml")["signals"]
ownership_doc = load("config/ownership.yaml")
scopes = ownership_doc["scopes"]
ownership = ownership_doc["ownership_specs"]
rules = load("config/recovery_rules.yaml")["rules"]

amap = {x["action_id"]: x for x in actions}
tmap = {x["edge_id"]: x for x in transitions}
pmap = {x["profile_id"]: x for x in profiles}
gmap = {x["guard_set_id"]: x for x in guards}
smap = {x["signal_id"]: x for x in signals}
scopemap = {x["scope_ref"]: x for x in scopes}
omap = {x["ownership_spec_id"]: x for x in ownership}
rmap = {x["rule_id"]: x for x in rules}

check(len(actions) == 36 and len(amap) == 36, "SEMANTIC Action count/ID uniqueness must be 36")
check(len(transitions) == 13 and len(tmap) == 13, "SEMANTIC Transition example count/ID uniqueness must be 13")
check(len(profiles) == 7 and len(pmap) == 7, "SEMANTIC Profile count/ID uniqueness must be 7")
check(len(rules) == 5 and len(rmap) == 5, "SEMANTIC RecoveryRule count/ID uniqueness must be 5")
check(len(signals) == len(smap), "SEMANTIC duplicate Signal ID")
check(len(guards) == len(gmap), "SEMANTIC duplicate GuardSet ID")
check(len(scopes) == len(scopemap), "SEMANTIC duplicate Scope ID")
check(all(a["review_status"] == "under_review" and a["runtime_availability"] == "blocked" for a in actions),
      "SEMANTIC all Actions must remain under_review/blocked")
check(all(t["review_status"] == "under_review" and not t["runtime_enabled"] for t in transitions),
      "SEMANTIC all Transition examples must remain under_review/runtime_enabled=false")
check(all(not r["runtime_enabled"] and r["review_status"] == "under_review" for r in rules),
      "SEMANTIC all RecoveryRules must remain under_review/disabled")

# Action -> Guard/Ownership/Scope references.
for a in actions:
    for key in ("entry_guard_set_id", "exit_guard_set_id", "stable_guard_set_id"):
        check(a[key] in gmap, f'SEMANTIC {a["action_id"]} missing GuardSet {a[key]}')
    check(a["ownership_spec_id"] in omap, f'SEMANTIC {a["action_id"]} missing OwnershipSpec')
    for sid in a["control_scope"]["scope_refs"]:
        check(sid in scopemap, f'SEMANTIC {a["action_id"]} missing Scope {sid}')
    check(a["parameter_refs_status"] == "pending", f'SEMANTIC {a["action_id"]} parameter refs should be pending')
    if a["action_id"] == "PASSIVE_OUTPUT":
        check(a["terminal"] is True, "SEMANTIC PASSIVE_OUTPUT must be terminal")
    if a["action_id"] == "DAMPING_SAFE":
        check(a["latched"] is True, "SEMANTIC DAMPING_SAFE must be latched")

# Guard AST: every signal and GuardSet ref must exist; no arbitrary code operator.
allowed_ops={"all","any","not","compare","between","in","within","rate","dwell","debounce","confidence","fresh","ref"}
def walk_pred(node, owner):
    if isinstance(node, dict):
        if "op" in node:
            check(node["op"] in allowed_ops, f"SEMANTIC {owner} unknown Predicate op {node['op']}")
        if node.get("op") == "ref":
            check(node.get("guard_set_id") in gmap, f"SEMANTIC {owner} dangling GuardSet ref")
        if "signal_id" in node:
            check(node["signal_id"] in smap, f"SEMANTIC {owner} dangling Signal ref {node['signal_id']}")
        for v in node.values():
            walk_pred(v, owner)
    elif isinstance(node, list):
        for v in node:
            walk_pred(v, owner)
for g in guards:
    walk_pred(g.get("expression"), g["guard_set_id"])

for s in signals:
    check(bool(s["unit"]) and bool(s["frame"]) and bool(s["source"]), f'SEMANTIC {s["signal_id"]} unit/frame/source missing')
    check(s["missing_policy"] == "unknown", f'SEMANTIC {s["signal_id"]} missing policy must be unknown')
    check(s["nominal_rate_hz"]["status"] == "pending" and s["freshness_ms"]["status"] == "pending",
          f'SEMANTIC {s["signal_id"]} rate/freshness must remain pending')

# Profile parameter schema and edge parameter completeness.
for p in profiles:
    check(p["precondition_guard_set_id"] in gmap, f'SEMANTIC Profile {p["profile_id"]} precondition Guard missing')
for t in transitions:
    eid=t["edge_id"]
    if t["from_action_id"] is not None:
        check(t["from_action_id"] in amap, f"SEMANTIC {eid} missing source Action")
    else:
        check(t.get("source_selector", {}).get("rule_id") == "REC-05", f"SEMANTIC {eid} invalid source selector")
    check(t["to_action_id"] in amap, f"SEMANTIC {eid} missing target Action")
    pid=t["profile"]["profile_id"]
    check(pid in pmap, f"SEMANTIC {eid} missing Profile {pid}")
    if pid in pmap:
        required={x["name"] for x in pmap[pid]["parameter_schema"] if x.get("required")}
        actual=set(t["profile"]["parameter_values"])
        check(required.issubset(actual), f"SEMANTIC {eid} missing Profile parameters {sorted(required-actual)}")
    check(t["edge_guard"]["guard_set_id"] in gmap, f"SEMANTIC {eid} edge Guard missing")
    check(t["profile"]["precondition_guard_set_id"] in gmap, f"SEMANTIC {eid} Profile Guard missing")
    if t["source_exit"].get("guard_set_id"):
        check(t["source_exit"]["guard_set_id"] in gmap, f"SEMANTIC {eid} source exit Guard missing")
    if t["target_entry"].get("guard_set_id"):
        check(t["target_entry"]["guard_set_id"] in gmap, f"SEMANTIC {eid} target entry Guard missing")
    if t["kind"] in ("recovery","reset"):
        check(t["kind"] != "normal", f"SEMANTIC {eid} recovery/reset cannot be normal")
    if t["edge_id"]=="E003":
        check(t["context"].get("source_mode") is None and t["context"].get("source_mode_raw")=="R",
              "SEMANTIC E003 raw source_mode=R must remain UNKNOWN")
    if t["edge_id"]=="E099":
        check(t["context"].get("form") and t["context"].get("return_anchor"),
              "SEMANTIC DAMPING_SAFE reset must include form and return_anchor")
    for k,v in t["timeouts"].items():
        if isinstance(v,dict) and "status" in v:
            check(v["status"]=="pending", f"SEMANTIC {eid} timeout {k} must remain pending")
    for pval in t["profile"]["parameter_values"].values():
        if isinstance(pval,dict) and pval.get("status")=="pending":
            check(pval.get("value") is None, f"SEMANTIC {eid} pending parameter must have null value")

# PASSIVE_OUTPUT has no software successor.
check(not any(t.get("from_action_id")=="PASSIVE_OUTPUT" for t in transitions),
      "SEMANTIC PASSIVE_OUTPUT must have no software successor")
# Cross-form ordinary edges only pass through explicit Q2B/B2Q bridge Actions.
for t in transitions:
    if t["from_action_id"] is None:
        continue
    sf=amap[t["from_action_id"]]["form_scope"]
    tf=amap[t["to_action_id"]]["form_scope"]
    cross=(sf=="quad" and tf=="biped") or (sf=="biped" and tf=="quad")
    if cross and t["kind"]=="normal":
        check(t["from_action_id"] in ("Q2B_TRANSITION","B2Q_TRANSITION") or
              t["to_action_id"] in ("Q2B_TRANSITION","B2Q_TRANSITION"),
              f"SEMANTIC {t['edge_id']} crosses forms without Q2B/B2Q")

# Recovery rule references, precedence, and audit expansion count.
expanded=0
for r in rules:
    check(r["target_action_id"] in amap, f'SEMANTIC {r["rule_id"]} missing target Action')
    check(r["guard_set_id"] in gmap, f'SEMANTIC {r["rule_id"]} missing GuardSet')
    for aid in r["source_action_ids"]:
        check(aid in amap, f'SEMANTIC {r["rule_id"]} missing source Action {aid}')
    expanded += len(r["source_action_ids"])
check(expanded==98, f"SEMANTIC Recovery audit expansion must be 98, got {expanded}")
check(load("config/recovery_rules.yaml")["runtime_selection"]["precedence_order"] ==
      ["hardware_override","safety_takeover","recovery"], "SEMANTIC Recovery precedence mismatch")
# Scope/Ownership consistency.
for o in ownership:
    for sid in o["scope_refs"]:
        check(sid in scopemap, f'SEMANTIC {o["ownership_spec_id"]} missing scope {sid}')
    check(o["writer_cardinality"]=="single_writer_per_scope", f'SEMANTIC {o["ownership_spec_id"]} writer cardinality invalid')
# ID registry coverage.
idreg=load("config/id_registry.yaml")
registered={(x["object_type"],x["object_id"]) for x in idreg["entries"]}
for typ, ids in [
("Action",amap.keys()),("Edge",tmap.keys()),("Profile",pmap.keys()),("Guard",gmap.keys()),
("Signal",smap.keys()),("Scope",scopemap.keys()),("RecoveryRule",rmap.keys())]:
    for ident in ids:
        check((typ,ident) in registered, f"SEMANTIC IDRegistry missing {typ}:{ident}")
# Bad config catalogue.
bad_files=list((ROOT/"examples/bad_configs").glob("BAD-*.json"))
check(len(bad_files)==12, f"SEMANTIC expected 12 bad configs, got {len(bad_files)}")
codes={row[0] for row in csv.reader((ROOT/"validation/error_codes.csv").open(encoding="utf-8-sig"))}
for p in bad_files:
    item=json.loads(p.read_text(encoding="utf-8"))
    check(item["expected_error"] in codes, f"SEMANTIC {p.name} expected error code not catalogued")
# Bundle content consistency.
check(len(bundle["actions"])==len(actions) and len(bundle["transitions"])==len(transitions),
      "SEMANTIC full_example does not match split config counts")
check(bundle["release_state"]=="design_only_blocked_not_runtime_loadable",
      "SEMANTIC full_example must remain blocked")

if errors:
    print("FAIL",len(errors),"errors")
    for e in errors: print("-",e)
    sys.exit(1)
print("PASS")
print("Actions:",len(actions),"Transition examples:",len(transitions),"Profiles:",len(profiles))
print("Signals:",len(signals),"GuardSets:",len(guards),"Scopes:",len(scopes))
print("RecoveryRules:",len(rules),"Recovery audit expansions:",expanded)
print("Bad configs:",len(bad_files),"Error codes:",len(codes)-1)
print("Runtime-enabled Actions/Transitions/RecoveryRules: 0")

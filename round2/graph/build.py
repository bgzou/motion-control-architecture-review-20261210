#!/usr/bin/env python3
"""Offline builder. Python 3.9+ standard library only. Run in this directory."""
from pathlib import Path
from zipfile import ZipFile
from xml.etree import ElementTree as ET
import json, re, collections, sys, csv
ROOT=Path(__file__).resolve().parent
N={'s':'http://schemas.openxmlformats.org/spreadsheetml/2006/main','r':'http://schemas.openxmlformats.org/officeDocument/2006/relationships'}
def read_xlsx(path):
    with ZipFile(path) as z:
        wb=ET.fromstring(z.read('xl/workbook.xml')); rel=ET.fromstring(z.read('xl/_rels/workbook.xml.rels'))
        paths={x.attrib['Id']:x.attrib['Target'] for x in rel}
        shared=[]
        if 'xl/sharedStrings.xml' in z.namelist():
            shared=[''.join(t.text or '' for t in x.findall('.//s:t',N)) for x in ET.fromstring(z.read('xl/sharedStrings.xml'))]
        result={}
        for s in wb.findall('s:sheets/s:sheet',N):
            target=paths[s.attrib['{'+N['r']+'}id']]; target=target.lstrip('/') if target.startswith('/') else 'xl/'+target
            root=ET.fromstring(z.read(target)); rows=[]
            for row in root.findall('.//s:sheetData/s:row',N):
                values={}
                for c in row.findall('s:c',N):
                    letters=re.match(r'[A-Z]+',c.attrib['r']).group(); col=0
                    for k in letters: col=col*26+ord(k)-64
                    v=c.find('s:v',N); typ=c.attrib.get('t')
                    if typ=='inlineStr': val=''.join(t.text or '' for t in c.findall('.//s:t',N))
                    elif v is None: val=''
                    elif typ=='s': val=shared[int(v.text)]
                    else: val=v.text or ''
                    values[col-1]=val
                if any(values.values()):rows.append(values)
            if not rows:continue
            header=rows[0]; result[s.attrib['name']]=[{v:r.get(k,'') for k,v in header.items() if v} for r in rows[1:]]
        return result

def make_data(book):
    actions=book['Actions']; explicit=book['Routes']; profiles=book['Profiles']; rules=book['RecoveryRules']; deps=book['Dependencies']; scenes=book['Scenarios']; issues=book['OpenIssues']
    errors=[]; warnings=[]
    def unique(rows,key):
        found=set()
        for r in rows:
            v=r.get(key,'')
            if not v or v in found: errors.append(f'{key} 空值或重复: {v}')
            found.add(v)
        return found
    ids=unique(actions,'Action ID'); pids=unique(profiles,'profile_id'); unique(rules,'rule_id'); unique(scenes,'scenario_id'); unique(explicit,'edge_id')
    edges=[dict(x,origin='显式') for x in explicit]
    for rule in rules:
        srcs=[s.strip() for s in rule['sources'].split(';') if s.strip()]
        if len(set(srcs))!=len(srcs): errors.append(rule['rule_id']+' 源重复')
        for src in srcs:
            edges.append(dict(edge_id=rule['rule_id']+'::'+src, **{'from':src,'to':rule['to']},event=rule['event'],kind='异常',initiator='安全管理器/硬件保护',source_exit='N/A：独立安全规则优先',target_entry=rule['to']+'.entry',edge_guard=rule['guard'],profile_id=rule['profile_id'],timeout='按安全配置；待冻结',rejection='不适用则保持必要控制并重新分类；硬件保护独立',failure='按独立安全分级处理；不得无上限重试',context=rule['context'],status=rule['status'],source=rule['source'],origin=rule['rule_id']))
    edgeids=unique(edges,'edge_id'); edge_map={e['edge_id']:e for e in edges}
    for e in edges:
        for k in ('from','to'):
            if e[k] not in ids:errors.append(e['edge_id']+' 无效Action引用 '+e[k])
        if e['profile_id'] not in pids:errors.append(e['edge_id']+' 无效profile引用')
        for key in ('event','kind','initiator','edge_guard','source_exit','target_entry','rejection','failure','status','source'):
            if not e.get(key):errors.append(e['edge_id']+' 缺少 '+key)
        if e['kind'] not in ('正常','中断','异常','恢复','复位'):errors.append(e['edge_id']+' 未知边类型')
        if e['source_exit']!=e['from']+'.exit' and not e['source_exit'].startswith('N/A'):errors.append(e['edge_id']+' 源条件引用不一致')
        if e['target_entry']!=e['to']+'.entry':errors.append(e['edge_id']+' 目标条件引用不一致')
        if e['from']=='PASSIVE_OUTPUT':errors.append(e['edge_id']+' 终端硬件状态不能有普通后继')
    for d in deps:
        if d['action'] not in ids or d['depends_on'] not in ids:errors.append('依赖引用错误 '+str(d))
    for sc in scenes:
        seq=sc['edge_ids'].split(';'); prev=None
        for eid in seq:
            e=edge_map.get(eid)
            if not e:errors.append(sc['scenario_id']+' 找不到边 '+eid);continue
            if prev and prev['to']!=e['from']:errors.append(sc['scenario_id']+' 路径不连续 '+eid)
            prev=e
    incoming=collections.Counter(e['to'] for e in edges if e['status']!='禁用'); outgoing=collections.Counter(e['from'] for e in edges if e['status']!='禁用')
    for a in actions:
        aid=a['Action ID']
        if not incoming[aid]:warnings.append(aid+' 没有有效入边（启动/复位入口需确认）')
        if not outgoing[aid] and aid!='PASSIVE_OUTPUT':warnings.append(aid+' 没有有效出边')
        if not any(e['from']==aid and e['kind']=='异常' for e in edges) and aid!='PASSIVE_OUTPUT':warnings.append(aid+' 缺少异常规则')
        if a['用户可中断'].startswith('是') and not any(e['from']==aid and e['kind']=='中断' for e in edges):warnings.append(aid+' 可中断但无中断边')
    pairs=collections.Counter((e['from'],e['to'],e['event'],e['context']) for e in edges)
    for k,v in pairs.items():
        if v>1: warnings.append('重复候选边：'+' / '.join(k))
    warnings += ['所有候选边均须逐项评审；检查只覆盖结构，不证明物理安全。','公共安全规则为条件式候选，不能作为无条件软件跳转；PASSIVE_OUTPUT仅是硬件安全状态。','UPPER_BODY_RETURN_HOME_PD 仅限双足、LEASH 仅限四足、TEACH_DRAG 仅限双足非承载上肢；图论路径不保证可执行。','源表中的自然语言条件尚未转成机器可执行谓词，阈值、超时及完整关节映射待冻结。','四足上肢定义需确认；四足不开放 UPPER_BODY_RETURN_HOME_PD 路由；四足示教入口已删除。']
    return dict(version='V1.4 Review Prototype',actions=actions,edges=edges,profiles=profiles,rules=rules,dependencies=deps,scenarios=scenes,issues=issues,validation={'errors':errors,'warnings':warnings},stats={'actions':len(actions),'explicit':len(explicit),'expanded':len(edges)-len(explicit),'rules':len(rules),'profiles':len(profiles),'scenarios':len(scenes),'verified':sum(e['status']=='已验证' for e in edges)})

def write_utf8(path,text):
    # Keep generated text platform-independent (UTF-8, LF) so diffs stay reviewable.
    with path.open('w',encoding='utf-8',newline='\n') as f:f.write(text)

def main():
    book=read_xlsx(ROOT/'Action_Design.xlsx'); data=make_data(book)
    serial=json.dumps(data,ensure_ascii=False,indent=2)
    report=['# Action Graph 结构检查','',f"- Action: {data['stats']['actions']}",f"- 显式边: {data['stats']['explicit']}",f"- 公共规则展开边: {data['stats']['expanded']}",f"- 错误: {len(data['validation']['errors'])}",f"- 提醒: {len(data['validation']['warnings'])}",'','## 错误']+[ '- '+x for x in data['validation']['errors']]+['','## 提醒']+['- '+x for x in data['validation']['warnings']]
    write_utf8(ROOT/'Validation_Report.md','\n'.join(report))
    if data['validation']['errors']:
        print('\n'.join(data['validation']['errors']));sys.exit('Validation failed; HTML not regenerated.')
    write_utf8(ROOT/'action_graph.json',serial)
    # JSON is valid YAML 1.2; export same contract without imposing a runtime configuration format.
    write_utf8(ROOT/'action_graph.yaml','# YAML 1.2 (JSON subset). Design contract only; NOT runtime config.\n'+serial+'\n')
    # Never interpolate raw spreadsheet data as executable JS or markup.
    safe=json.dumps(data,ensure_ascii=False).replace('<','\\u003c').replace('>','\\u003e').replace('&','\\u0026')
    tpl=(ROOT/'viewer_template.html').read_text(encoding='utf-8')
    assert tpl.count('__GRAPH_DATA__')==1
    write_utf8(ROOT/'Action_Graph.html',tpl.replace('__GRAPH_DATA__',safe))
    # Mermaid snapshots by group, normal edges only. IDs unmodified; captions safe.
    parts=['# Collie Action Graph — 自动生成','', '> 候选设计路由。完整异常边、上下文和详情请用离线HTML。','']
    for group in dict.fromkeys(a['分组'] for a in data['actions']):
        acts=[a for a in data['actions'] if a['分组']==group]; keys={a['Action ID'] for a in acts}; ee=[e for e in data['edges'] if e['kind']=='正常' and e['status']!='禁用' and (e['from'] in keys or e['to'] in keys)]
        visible=keys|{e[k] for e in ee for k in ['from','to']}; parts+=['## '+group,'','```mermaid','flowchart LR']
        for a in data['actions']:
            if a['Action ID'] in visible:parts.append('  '+a['Action ID']+'["'+a['Action ID']+'"]')
        for e in ee:parts.append('  '+e['from']+' -->|'+e['edge_id']+'| '+e['to'])
        parts+=['```','']
    write_utf8(ROOT/'Action_Graph.md','\n'.join(parts))
    # Test checklist: every explicit and generated edge, separate conditions and test status.
    with (ROOT/'Route_Test_Matrix.csv').open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.writer(f,lineterminator='\n'); writer.writerow(['edge_id','from','to','kind','guard','context','验收1_准入满足与交接','验收2_拒绝/等待','验收3_执行失败/安全接管','验证状态','证据链接'])
        for e in data['edges']:writer.writerow([e['edge_id'],e['from'],e['to'],e['kind'],e['edge_guard'],e['context'],'待测试：验证条件、控制连续性与结果状态','待测试：条件不满足保持必要控制','待测试：故障注入与安全分流','未验证',''])
    # Optional pilot runtime projection: 13 representative transitions. Off by default.
    if '--emit-switch-config' in sys.argv:
        import switch_config
        switch_config.emit(book, data, ROOT)
    print(json.dumps(data['stats'],ensure_ascii=False)); print('Structural errors:',len(data['validation']['errors']))
if __name__=='__main__':main()

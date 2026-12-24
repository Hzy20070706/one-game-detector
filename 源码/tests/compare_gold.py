# 和 PresentMon 官方的标准答案逐帧对比
# 用法：先对每份记录跑 etl_replay.exe test_case_N.etl 0 > 输出文件夹/rN.csv，再 python3 compare_gold.py 输出文件夹 PresentMon源码文件夹 0 1 2 3 4 5
import csv,sys
def go(i):
    mine={}
    for l in open(f'{sys.argv[1]}/r{i}.csv'):
        v=l.split(','); mine.setdefault(round(float(v[0])),[]).append([float(x) for x in v[1:]])
    G=list(csv.DictReader(open(f'{sys.argv[2]}/Tests/Gold/test_case_{i}_v2.csv',encoding='utf-8-sig')))
    hit=0; d={k:[] for k in('FrameTime','CPUBusy','GPULatency','GPUBusy','DisplayLatency','DisplayedTime')}; mode=0; na=0
    names={'Hardware: Legacy Flip':1,'Hardware: Legacy Copy to front buffer':2,'Hardware: Independent Flip':3,'Composed: Flip':4,'Composed: Copy with GPU GDI':5,'Composed: Copy with CPU GDI':6,'Hardware Composed: Independent Flip':7}
    for g in G:
        q=int(g['CPUStartQPC']) if 'CPUStartQPC' in g else None
        m=next((mine[x] for x in(q,q-1,q+1) if x in mine),None)
        if not m: continue
        m=min(m,key=lambda r:abs(r[0]-float(g['FrameTime']))); hit+=1
        for k,j in(('FrameTime',0),('CPUBusy',1),('GPULatency',3),('GPUBusy',4),('DisplayLatency',5),('DisplayedTime',6)):
            try: d[k].append(abs(float(g[k])-m[j]))
            except ValueError: na+= (m[j]>=0 and k=='DisplayLatency')
        mode+= names.get(g['PresentMode'],0)==int(m[7])
    n=max(hit,1)
    print(f"case {i}: 标准 {len(G)} 帧 对上 {hit} 上屏方式一致 {mode} 该没上屏却有 {na} | "+' '.join(f"{k}: 最大差{max(v or [0]):.3f} >0.01的{sum(x>0.01 for x in v)}" for k,v in d.items()))
for i in sys.argv[3:]: go(i)

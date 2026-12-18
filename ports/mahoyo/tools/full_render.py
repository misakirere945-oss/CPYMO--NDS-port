"""Render every compiled scene; reusable sampled layer plans for long motions,
RGB555 stream for the original 197.25-second OP. AGPL-3.0-or-later.
"""
import concurrent.futures,copy,hashlib,json,math,os,pickle,sys,traceback
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from full_scene import Assets,Compositor,Actor,Scene,WORK,ROOT,TEXTURES,pack_npi,sampling,write_composition,decode_text,data_literal
from nms_codec import write as write_nms
from prologue_scene import Track

STREAMS=WORK/'streams';BACKGROUNDS=WORK/'backgrounds';REPORTS=WORK/'render-records'
_assets=None;_compositor=None

def initialize():
    global _assets,_compositor
    if _assets is None:_assets=Assets();_compositor=Compositor(_assets)

def background(name,plan):
    path=BACKGROUNDS/(name+'.npi')
    if path.exists():return
    image=_compositor.image(plan).convert('RGBA');packed,_=pack_npi(image)
    temp=path.with_suffix('.'+str(os.getpid())+'.tmp');temp.write_bytes(packed);temp.replace(path)

def credits(job):
    target=WORK/'generated';target.mkdir(exist_ok=True)
    font=ImageFont.truetype(str(ROOT/'work/engine_source/cpymo-tool/nds-converter/fonts/NotoSansCJKsc-Regular.otf'),48)
    rows=[]
    for text in job['texts']:
        text=text.replace('\\n',' ')
        line=''
        for ch in text:
            if font.getlength(line+ch)>940:rows.append(line);line=''
            line+=ch
        rows.append(line)
    full=Image.new('RGBA',(1024,max(1024,(len(rows)+14)*64)))
    d=ImageDraw.Draw(full)
    for i,row in enumerate(rows):d.text((512,640+i*64),row,anchor='mt',font=font,fill='white')
    names=[]
    for y in range(0,full.height,1024):
        name='__generated_cr_'+job['name']+'_'+str(y//1024);full.crop((0,y,1024,y+1024)).save(target/(name+'.png'));names.append(name)
    times,end,loop=sampling(job['duration_ms'],100)
    plans=[]
    for t in times:
        top=-max(0,full.height+576)*min(t/1000,job['duration_ms'])/job['duration_ms']
        s=Scene()
        for i,name in enumerate(names):
            ypos=top+i*1024
            if ypos<576 and ypos+1024>0:s.actors[str(i)]=Actor({'storage':name,'left':0,'top':ypos,'index':i+1000})
        plans.append(_compositor.plan(s,t/1000))
    result=write_composition(STREAMS/(job['name']+'.nms'),plans,times,end,loop,0)
    background(job['name'],plans[-1]);return result

def render(job):
    initialize();name=job['name'];record_path=REPORTS/(name+'.json')
    if record_path.exists():return json.loads(record_path.read_text())
    if job.get('special')=='credits':result=credits(job)
    else:
        scene=job['scene'];times,end,loop_start=sampling(job['intro_ms'],job['loop_ms'])
        assert len(times)<=18000,(job['source'],len(times))
        plans=[_compositor.plan(scene,t/1000) for t in times]
        result=write_composition(STREAMS/(name+'.nms'),plans,times,end,loop_start,job['fade_ms']*1000)
        final=copy.deepcopy(scene);final.finish();background(name,_compositor.plan(final,job['intro_ms']))
    result['source']=job['source'];record_path.write_text(json.dumps(result,ensure_ascii=False));return result

def file_jobs(path):
    initialize()
    jobs=pickle.loads(Path(path).read_bytes())['jobs'];results=[];errors=[]
    for job in jobs:
        try:results.append(render(job))
        except Exception as exc:errors.append({'source':job['source'],'page':job.get('page'),'name':job['name'],'error':repr(exc),'trace':traceback.format_exc()})
    return results,errors

def metadata_track(obj):
    props,rows,length=obj['timeline'];last={'center':512,'vcenter':288,'opacity':255,'visible':1,'type':13}
    if obj.get('className')=='BGObject':last.update(storage='black',left=-48,top=-48)
    keys=[];blank=0;tween=0
    for row in rows:
        if row[0] is None:continue
        if row[1] is not None:blank=row[1]
        if row[2] is not None:tween=row[2]
        for prop,v in zip(props,row[5:5+len(props)]):
            if v is not None and v!='~':last[prop]=v
        last['visible']=not bool(blank)
        keys.append((row[0]*50,'l' if tween else 'n',dict(last)))
    return Track(keys)

def opening(fps=6):
    initialize();name='mh_opening_full';path=REPORTS/(name+'.json')
    if path.exists():return json.loads(path.read_text())
    data=json.loads((ROOT/'work/opening-timeline.json').read_text());objects=data['scenes'][1][0]
    # TLPageObject.createAction transitions from the PREVIOUS page to the
    # NEXT page over their key interval. `progress` is an editor preview
    # property, often null, not the runtime transition progress.
    page_keys=[];active_page=0
    for row in objects[0]['timeline'][1]:
        if row[0] is None:continue
        if row[5] is not None and row[5]!='~':active_page=int(row[5])
        page_keys.append((row[0]*50,active_page))
    def page_mix(t):
        for (start,a),(end,b) in zip(page_keys,page_keys[1:]):
            if t<end:return a,b,max(0,min(1,(t-start)/(end-start))) if a!=b else 0
        return active_page,active_page,0
    groups=[]
    for ob in objects:
        if ob.get('className')!='BGObject':continue
        bg=Actor({},'bg',metadata_track(ob));scene=Scene(bg)
        for child in ob.get('children',[]):scene.actors[str(child['uuid'])]=Actor({},'fg',metadata_track(child))
        groups.append(scene)
    assert len(groups)==2
    times,end,loop=sampling(197250,100,fps)
    def frames():
        for time in times:
            t=time/1000;a,b,progress=page_mix(t)
            first=_compositor.image(_compositor.plan(groups[a],t))
            yield first if a==b or progress<=0 else Image.blend(first,_compositor.image(_compositor.plan(groups[b],t)),progress)
    result=write_nms(STREAMS/(name+'.nms'),frames(),times,end,loop,0,fps)
    result.update(name=name,source='opening.ks',original_timeline_duration_ms=197250)
    final=Image.new('RGBA',(256,192),'black');(BACKGROUNDS/(name+'.npi')).write_bytes(pack_npi(final)[0])
    path.write_text(json.dumps(result,ensure_ascii=False));return result

def main():
    for p in (STREAMS,BACKGROUNDS,REPORTS):p.mkdir(parents=True,exist_ok=True)
    files=sorted((WORK/'jobs').glob('*.pkl'));all_results={};all_errors=[]
    workers=int(os.environ.get('MAHOYO_RENDER_WORKERS','4'))
    with concurrent.futures.ProcessPoolExecutor(max_workers=workers) as pool:
        pending={pool.submit(file_jobs,p):p.name for p in files}
        for future in concurrent.futures.as_completed(pending):
            results,errors=future.result();all_results.update({r['name']:r for r in results});all_errors+=errors
            print('RENDERED',pending[future],'scenes',len(results),'errors',len(errors),'unique_done',len(all_results),flush=True)
            (WORK/'render-errors.json').write_text(json.dumps(all_errors,ensure_ascii=False,indent=2))
    if all_errors:raise RuntimeError(f'{len(all_errors)} scene errors; see render-errors.json')
    print('RENDERING ORIGINAL FULL OP',flush=True);op=opening();all_results[op['name']]=op
    (WORK/'render-index.json').write_text(json.dumps(list(all_results.values()),ensure_ascii=False,indent=2))
    print('ALL SCENES RENDERED',len(all_results),flush=True)

if __name__=='__main__':main()

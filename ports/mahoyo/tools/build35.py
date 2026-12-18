from common35 import *
from prologue_scene import attributes,tuples
from equations35 import Equations
import inspect,functools,gc
EQ=Equations(W/'mahoyo-review/Equations.dll')
DEFAULT={'zoomx':100.,'zoomy':100.,'srczoomx':100.,'srczoomy':100.,'rotate':0.,'srcrotate':0.,'opacity':255.,'brightness':0.,'contrast':0.,'xblur':0.,'yblur':0.,'visible':1.,'type':13.,'absolute':1000.,'center':0.,'vcenter':0.,'left':0.,'top':0.,'effect':'','storage':''}
class AuthoredTrack:
 def __init__(self,a,actor):
  rawprops=a['props'].split(',');self.props=[p.lstrip('-') for p in rawprops];self.discrete={p.lstrip('-') for p in rawprops if p.startswith('-')}|{'storage','type','visible','absolute','id','index'};self.loop=False;self.loop_start=0
  rows=tuples(a['keys']);self.duration=float(rows[-1][0]);self.base=dict(actor.props);self.nodes={}
  for pi,prop in enumerate(self.props):
   prev=DEFAULT.get(prop,actor.props.get(prop,0));accel=0;curve='n';nodes=[]
   for row in rows:
    assert len(row)==len(self.props)+3,(a,row)
    if row[1]!='':accel=int(float(row[1]))
    if row[2]!='':curve=row[2]
    value=row[pi+3]
    if value=='~':continue
    if value!='':
     try:prev=float(value)
     except ValueError:prev=value
    nodes.append((float(row[0]),prev,accel,curve))
   if nodes[0][0]>0:nodes.insert(0,(0,DEFAULT.get(prop,self.base.get(prop,0)),0,'n'))
   self.nodes[prop]=nodes
  self.keys=[(float(row[0]),row[2] or 'l',self.at(float(row[0]))) for row in rows]
 def at(self,t):
  out=dict(self.base)
  for prop,ns in self.nodes.items():
   value=ns[-1][1]
   for (t0,v,e,c),(t1,w,_,_) in zip(ns,ns[1:]):
    if t<t1:
     value=v
     if prop not in self.discrete and c=='l' and isinstance(v,(int,float)) and isinstance(w,(int,float)) and t1>t0:
      value=v+(w-v)*EQ.calc(e,max(0,min(1,(t-t0)/(t1-t0))))
     break
   out[prop]=value
  return out

def canon(v):
 try:return float(v)
 except (ValueError,TypeError):return str(v)

def apply_actions(scene,lines):
 s=copy.deepcopy(scene);done=[]
 for line in lines:
  cmd=line.split()[0][1:];a=attributes(line);actor=None
  if cmd=='bgact':actor=s.bg
  elif 'id' in a:actor=next((v for k,v in s.actors.items() if canon(v.props.get('id',''))==canon(a['id'])),None)
  else:actor=next((v for v in s.actors.values() if v.props.get('storage')==a.get('storage') and (cmd!='partbgact' or v.mode=='part')),None)
  assert actor is not None,(cmd,a.get('id'),a.get('storage'))
  actor.track=AuthoredTrack(a,actor);done.append(a.get('id',a.get('storage')))
 return s,done

def corrected(pre,index):
 obj=pickle.loads((R/'corrected-IR'/(pre+'.pkl')).read_bytes());j=obj['jobs'][index];text=(R/'source'/obj['source']).read_text(encoding='utf-8-sig')
 if pre=='s125':
  start=text.index('@bgact page=back props=-storage,left,top,rotate keys=(0,3,l,im17ep02,-95,-1260,-4)');end=text.index('@trans',start)
 elif pre=='s027':
  start=text.index('@bgact page=fore props=-storage,left,top,afx,afy,rotate,zoomx,zoomy,-contrast');end=text.index('@se delay=350',start)
 else:raise ValueError(pre)
 lines=[l for l in text[start:end].splitlines() if re.match(r'@(bgact|fgact|partbgact)\s',l)]
 scene,done=apply_actions(j['scene'],lines);return j,scene,done

def compositor():
 # Same offline source quality and corrected ColorDodge5 blending as release .34.
 code=inspect.getsource(sq.Compositor.image).replace('scale=1;canvas=','scale=4;canvas=')
 code=code.replace('warped=src.transform(',"warped=src.convert('RGBa').transform(").replace('Image.Resampling.BICUBIC)\n',"Image.Resampling.BICUBIC).convert('RGBA')\n")
 code=code.replace('elif mode in (21,22):mixed=np.where(col>=1,1,np.minimum(1,old/np.maximum(1/255,1-col)))','''elif mode==21:mixed=np.where(col>=1,1,np.minimum(1,old/np.maximum(1/255,1-col)))
   elif mode==22:
    a8=np.floor(np.clip(alpha*255,0,255));faded=np.floor(np.clip(col*255+.5,0,255)*a8/256)/255
    mixed=np.minimum(1,old/np.maximum(1/255,1-faded));alpha=np.ones_like(alpha)''')
 ns=dict(sq.__dict__);exec(code.lstrip(),ns)
 class AA(sq.Compositor):image=ns['image']
 return AA(sq.build_assets())

def fonts():
 r=Resources();rows=[]
 for tag,suf in [('original',''),('cleared','_b')]:
  for name in ['archive','cgmode','soundmode','back']:
   source='title_'+name+suf
   try:im=r.image(source)[0].convert('RGBA')
   except KeyError:im=r.image('title_'+name)[0].convert('RGBA')
   fw=im.width//4;cell=Image.new('RGBA',(256,12));scale=11/26
   for state in range(2):
    glyph=im.crop((state*fw,0,(state+1)*fw,im.height));glyph=glyph.resize((round(fw*scale),round(im.height*scale)),Image.Resampling.LANCZOS)
    cell.alpha_composite(glyph,(128*state+(128-glyph.width)//2,0))
   target=('mh_titlebtn_v034_cgmode'+('_b' if tag=='cleared' else '')) if name=='cgmode' else f'mh_titlebtn_v031_{tag}_{name}'
   put(asset('system1',target,'.npi'),fs.pack_npi(cell)[0]);rows.append({'name':target,'original_art':source,'common_scale':scale,'cell':[128,12],'cap_height':11,'descender':'Cgmode g retained'})
 return rows

def build():
 src=Source();comp=compositor();records=[];previews=P/'previews';previews.mkdir(exist_ok=True)
 for pre,index in ([('s027',3)] if '--eye' in sys.argv else [('s125',61),('s027',3)]):
  job,scene,actors=corrected(pre,index);stream,bg,say=src.scene(pre,index);old=src.read(asset('system1',stream,'.nms'));h=HEADER.unpack_from(old);assert h[0]==b'NMS1'
  times=[e[3] for e in ENTRY.iter_unpack(old[36:36+16*h[4]])]
  def render(ms):return comp.image(comp.plan(scene,ms)).convert('RGB')
  for ms in ([0,1500,3000,4500,6000,12000,16000] if pre=='s125' else [0,300,550,800,1200,1600,2400,3200,5000]):
   render(ms).save(previews/f'{pre}-after-{ms:05}.png')
  print('Rendering',pre,stream,len(times),'frames',flush=True)
  result=write(G/asset('system1',stream,'.nms'),(render(t/1000) for t in times),times,h[5],h[6],h[7],h[3])
  # This fallback image is referenced only by this scene's anime_on/#bg pair.
  put(asset('bg',bg,'.npi'),fs.pack_npi(render(job['intro_ms']).convert('RGBA'))[0])
  records.append({'prefix':pre,'index':index,'source':job['source'],'page':job['page'],'stream':stream,'background':bg,'actors':actors,'fps':h[3],'frames':h[4],'duration_us':h[5],'loop_us':h[6],'transition_us':h[7],'timestamps_unchanged':True,'old_sha256':hashlib.sha256(old).hexdigest(),'new_sha256':result['sha256'],'bytes':result['bytes']})
  print('DONE',pre,result['bytes'],flush=True);comp._warp_cache.clear();comp.assets.rgba.cache_clear();gc.collect()
 if '--eye' in sys.argv and (P/'build-report.json').exists():
  records=[x for x in json.loads((P/'build-report.json').read_text())['scenes'] if x['prefix']!='s027']+records
 fr=fonts();report={'version':'0.3.35','font_items':fr,'scenes':records,'engine_changed':False,'script_changed':False,'original_scripts':'5a-5.ks/page1 and d-8.ks/page41','primary_easing':'Original Equations.dll scalar table in isolated x86 VM','resolution':[256,144],'viewport':[0,24,256,144],'bug_fixes':['Initial keyframe defaults for zoom/rotation','Inheritance of omitted interpolation and acceleration fields','Source bgact restored in ending shot'],'timings_preserved':True,'added_runtime_effects':False}
 (P/'build-report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2));print('BUILD COMPLETE',flush=True)
if __name__=='__main__':build()

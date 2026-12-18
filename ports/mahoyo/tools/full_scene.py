"""NMC1 affine scene compiler and independent RGB555 reference compositor.
No game code or plugins are executed. AGPL-3.0-or-later.
"""
import hashlib,json,math,re,struct,zlib,os
from dataclasses import dataclass,field
from functools import lru_cache
from pathlib import Path
import lz4.block
import numpy as np
from PIL import Image,ImageFilter,ImageDraw,ImageFont
from build_stage_test import Resources
from inspect_chart import Parser
from prologue_scene import Track
from nms_codec import HEADER,ENTRY,rgb555,sampling

ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'work/full';TEXTURES=WORK/'textures'
LAYER=struct.Struct('<4H6i4h')
LAYER2=struct.Struct('<4H6i8h')

def decode_text(b):
    if b.startswith((b'\xff\xfe',b'\xfe\xff')):return b.decode('utf-16')
    try:return b.decode('utf-8-sig')
    except UnicodeError:return b.decode('cp932')

def data_literal(text):
    text=re.sub(r'/\*.*?\*/','',text,flags=re.S).replace('(const)','')
    text=re.sub(r'0x[\da-fA-F.]+p[+-]?\d+',lambda m:repr(float.fromhex(m[0])),text)
    text=re.sub(r'0x[\da-fA-F]+',lambda m:str(int(m[0],16)),text)
    text=re.sub(r'(?<![\w])\+(?=\d)','',text)
    return Parser(text).value()

def pack_npi(image):
    alpha=image.getchannel('A').tobytes();has_alpha=not all(a==255 for a in alpha)
    raw=rgb555(image);w,h=image.size
    result=bytearray(struct.pack('<4sHHHHI',b'NPA4',w,h,w,h,has_alpha))
    for plane in [raw]+([alpha] if has_alpha else []):
        for at in range(0,len(plane),8192):
            block=plane[at:at+8192];packed=lz4.block.compress(block,store_size=False)
            if len(packed)>=len(block):packed=block
            result+=struct.pack('<HHI',len(packed),len(block),zlib.adler32(block))+packed
    return bytes(result),struct.pack('<4sHHHHI',b'NPI1',w,h,w,h,has_alpha)+raw+(alpha if has_alpha else b'')

class Assets:
    def __init__(self):
        self.resources=Resources();TEXTURES.mkdir(parents=True,exist_ok=True)
        self.effects=data_literal(decode_text(self.resources.raw('envcolor.ksc')))
        self.effects.update({'nega':[None,255,0,None,255,0,None,255,0,False],
                             'sepia':[.941,None,None,.784,None,None,.569,None,None,True]})

    @lru_cache(maxsize=2048)
    def texture(self,storage,effect='',brightness=0,contrast=0,blur=0):
        signature=json.dumps([storage,effect,float(brightness),float(contrast),float(blur)],ensure_ascii=False,separators=(',',':'))
        name='mt_'+hashlib.sha256(signature.encode()).hexdigest()[:24];meta=TEXTURES/(name+'.json')
        if meta.exists():return json.loads(meta.read_text())
        source_dir=WORK/'source-cache';source_dir.mkdir(exist_ok=True)
        source_id=hashlib.sha256(storage.encode()).hexdigest()[:24];source_meta=source_dir/(source_id+'.json');source_png=source_dir/(source_id+'.png')
        already_scaled=not storage.startswith('__') and source_meta.exists() and source_png.exists()
        if already_scaled:
            data=json.loads(source_meta.read_text());original=tuple(data['original']);tags=data['tags'];im=Image.open(source_png).convert('RGBA')
        elif storage.startswith('__clock_'):
            hour,minute=storage.split('_')[-2:];im=Image.new('RGBA',(1024,576))
            d=ImageDraw.Draw(im);d.rounded_rectangle((730,12,1008,100),radius=12,fill=(5,15,27,210),outline='#aabfcf',width=3)
            font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',48)
            d.text((869,56),f'{int(hour):02d}:{int(minute):02d}',anchor='mm',font=font,fill='white');tags={}
        elif storage.startswith('__noise_'):
            phase=int(storage.rsplit('_',1)[1]);rng=np.random.default_rng(100+phase)
            im=Image.fromarray(rng.integers(0,256,(36,64),dtype=np.uint8)).resize((1024,576),Image.Resampling.NEAREST).convert('RGBA');tags={}
        elif storage.startswith('__generated_'):
            im=Image.open(WORK/'generated'/(storage+'.png')).convert('RGBA');tags={}
        else:im,tags=self.resources.image(storage)
        if not already_scaled:original=im.size
        scale=min(.25,2048/max(original),math.sqrt(262144/(original[0]*original[1])))
        size=im.size if already_scaled else (max(1,round(im.width*scale)),max(1,round(im.height*scale)))
        if not already_scaled:
            im=im.resize(size,Image.Resampling.LANCZOS)
            if not storage.startswith('__'):
                temp=source_png.with_suffix('.'+str(os.getpid())+'.tmp');im.save(temp,format='PNG',compress_level=1);temp.replace(source_png)
                temp=source_meta.with_suffix('.'+str(os.getpid())+'.tmp');temp.write_text(json.dumps({'original':original,'tags':tags}));temp.replace(source_meta)
        array=np.asarray(im,dtype=np.float32).copy();rgb=array[:,:,:3]
        values=self.effects.get(effect)
        if effect.startswith('mono') and re.fullmatch('mono[0-9a-fA-F]{6}',effect):
            color=[int(effect[4+i:6+i],16)/255 for i in (0,2,4)]
            gray=rgb[:,:,0]*.299+rgb[:,:,1]*.587+rgb[:,:,2]*.114;rgb[:]=gray[:,:,None]*color
        elif values:
            if len(values)>9 and values[9]:
                gray=rgb[:,:,0]*.299+rgb[:,:,1]*.587+rgb[:,:,2]*.114;rgb[:]=gray[:,:,None]
            for i in range(3):
                gain,low,high=(values[i*3:i*3+3]+[None]*3)[:3]
                lo=0 if low is None else low;hi=255 if high is None else high
                rgb[:,:,i]=(lo+rgb[:,:,i]*(hi-lo)/255)*(1 if gain is None else gain)
        elif effect in ('monocro','monochrome'):
            gray=rgb[:,:,0]*.299+rgb[:,:,1]*.587+rgb[:,:,2]*.114;rgb[:]=gray[:,:,None]
        # Source contrast is signed [-127,127], not a percentage with default 100.
        factor=(127+max(-126,min(126,float(contrast))))/(127-max(-126,min(126,float(contrast))))
        rgb[:]=(rgb-127.5)*factor+127.5+float(brightness)
        im=Image.fromarray(np.uint8(np.clip(array,0,255)))
        if blur>0:im=im.filter(ImageFilter.GaussianBlur(float(blur)*scale))
        if all(lo==hi for lo,hi in im.getextrema()):im=im.resize((1,1));size=(1,1)
        packed,raw=pack_npi(im)
        for ext,data in [('.npi',packed),('.raw',raw)]:
            temp=TEXTURES/(name+ext+'.'+str(os.getpid())+'.tmp');temp.write_bytes(data);temp.replace(TEXTURES/(name+ext))
        result={'name':name,'storage':storage,'original':list(original),'physical':list(size),'tags':tags,
                'resident_bytes':len(raw)-16,'bytes':len(packed),'sha256':hashlib.sha256(packed).hexdigest(),'signature':signature}
        temp=meta.with_suffix('.'+str(os.getpid())+'.tmp');temp.write_text(json.dumps(result,ensure_ascii=False));temp.replace(meta);return result

    @lru_cache(maxsize=96)
    def pixels(self,name):
        data=(TEXTURES/(name+'.raw')).read_bytes();_,w,h,pw,ph,alpha=struct.unpack_from('<4sHHHHI',data)
        colors=np.frombuffer(data,dtype='<u2',count=w*h,offset=16).reshape(h,w)
        mask=np.frombuffer(data,dtype=np.uint8,offset=16+w*h*2).reshape(h,w) if alpha else None
        return colors,mask

@dataclass
class Actor:
    props:dict
    mode:str='fg'
    track:Track|None=None
    def at(self,time):return self.track.at(time) if self.track else self.props
    def finish(self):
        if self.track and not self.track.loop:self.props=self.track.at(self.track.duration);self.track=None

@dataclass
class Scene:
    bg:Actor=field(default_factory=lambda:Actor({'storage':'black'},'bg'))
    actors:dict=field(default_factory=dict)
    noise:int=0
    def all(self):return [self.bg]+list(self.actors.values())
    def finish(self):
        for actor in self.all():actor.finish()
    def durations(self):
        loops=[a.track for a in self.all() if a.track and a.track.loop]
        periods=[max(5,round((t.duration-t.loop_start)/5)*5) for t in loops]+([600] if self.noise else [])
        loop=math.lcm(*periods) if periods else 0
        if loop>120000:loop=max(periods)
        return (max([a.track.duration for a in self.all() if a.track and not a.track.loop]+[t.loop_start for t in loops]+[0]),loop)

def number(p,k,default):
    try:return float(p.get(k,default))
    except (ValueError,TypeError):return float(default)

def pivot(p,k,default,size):
    v=p.get(k,default)
    if v in ('center','void',None,-100000,-100000.0):return default
    if v in ('left','top'):return 0.
    if v in ('right','bottom'):return float(size)
    return number(p,k,default)

def descriptor(asset,actor,p):
    opacity=round(max(0,min(255,number(p,'opacity',255))))
    if not p.get('visible',1) or opacity==0:return None
    ow,oh=asset['original'];pw,ph=asset['physical'];tags=asset['tags']
    cx0=ow//2+float(tags.get('centerCorrect',0));cy0=oh//2+float(tags.get('verticalCorrect',0))
    zx=number(p,'zoomx',number(p,'zoom',100))/100;zy=number(p,'zoomy',number(p,'zoom',100))/100
    if abs(zx)<.0001 or abs(zy)<.0001:return None
    rad=math.radians(number(p,'rotate',0));cs=math.cos(rad);sn=math.sin(rad)
    if actor.mode=='part':
        w=number(p,'width',300);h=number(p,'height',300)
        left=number(p,'left',number(p,'center',512)-w/2);top=number(p,'top',number(p,'vcenter',288)-h/2)
        srcx=number(p,'srcleft',0);srcy=number(p,'srctop',0)
        sx=number(p,'srczoomx',number(p,'srczoom',100))/100;sy=number(p,'srczoomy',number(p,'srczoom',100))/100
        if abs(sx)<.0001 or abs(sy)<.0001:return None
        cx=pivot(p,'afx',w/2,w);cy=pivot(p,'afy',h/2,h)
        # PartBgPlugin.drawInner: transform the source around srcafx/srcafy,
        # then translate by -srcleft/-srctop. Source offsets are already image
        # coordinates; a blanket 48px overscan offset is incorrect here.
        px=pivot(p,'srcafx',ow/2,ow);py=pivot(p,'srcafy',oh/2,oh)
        sr=math.radians(number(p,'srcrotate',0));c=math.cos(sr);s=math.sin(sr)
        crop=np.array([[c/sx,-s/sx,px+(c*(srcx-px)-s*(srcy-py))/sx],
                       [s/sy,c/sy,py+(s*(srcx-px)+c*(srcy-py))/sy],[0,0,1.]])
    else:
        left=number(p,'left',number(p,'center',512)-cx0)
        top=number(p,'top',number(p,'vcenter',288)-cy0)
        if actor.mode=='bg':
            left=number(p,'left',(1024-ow)/2);top=number(p,'top',576-oh+48)
        cx=pivot(p,'afx',cx0,ow);cy=pivot(p,'afy',cy0,oh);w=ow;h=oh;crop=np.eye(3)
    # Verified KiriKiri drawAffine matrix and unscaled registration point.
    aa=.25*zx*cs;bb=.25*zy*sn;cc=.25*(left+cx-zx*cs*cx-zy*sn*cy)
    dd=-.25*zx*sn;ee=.25*zy*cs;ff=24+.25*(top+cy+zx*sn*cx-zy*cs*cy)
    det=aa*ee-bb*dd;ia=ee/det;ib=-bb/det;ic=-(ia*cc+ib*ff);id=-dd/det;ie=aa/det;iff=-(id*cc+ie*ff)
    if actor.mode=='part':
        inv=crop@np.array([[ia,ib,ic],[id,ie,iff],[0,0,1.]])
        ia,ib,ic=inv[0];id,ie,iff=inv[1]
    inverse=[ia*pw/ow,ib*pw/ow,ic*pw/ow,id*ph/oh,ie*ph/oh,iff*ph/oh]
    xs=[cc,aa*w+cc,bb*h+cc,aa*w+bb*h+cc];ys=[ff,dd*w+ff,ee*h+ff,dd*w+ee*h+ff]
    x0=max(0,math.floor(min(xs)));x1=min(256,math.ceil(max(xs)))
    y0=max(24,math.floor(min(ys)));y1=min(168,math.ceil(max(ys)))
    if x0>=x1 or y0>=y1:return None
    coefficients=[round(x*65536) for x in inverse]
    if any(not -(1<<31)<=x<(1<<31) for x in coefficients):raise ValueError(('Affine out of range',p))
    mode=p.get('type',13)
    modes={'ltPsNormal':13,'ltPsAdditive':14,'ltPsSubtractive':15,'ltPsMultiplicative':16,'ltPsScreen':17,'ltPsOverlay':18,'ltPsHardLight':19,'ltPsSoftLight':20,'ltPsColorDodge':21,'ltPsColorDodge5':22,'ltPsColorBurn':23,'ltPsLighten':24,'ltPsDarken':25,'ltPsDifference':26,'ltPsDifference5':27,'ltPsExclusion':28,'ltAlpha':13,'ltAddAlpha':14,'ltAdditive':14}
    mode=modes.get(mode,mode)
    try:mode=int(mode)
    except ValueError:raise ValueError(('Unknown blend',mode))
    if mode<13:mode={0:13,1:13,2:13,3:14,4:15,5:16,6:13,7:13,8:21,9:25,10:24,11:17,12:14}[mode]
    return asset['name'],(mode,opacity,0,*coefficients,x0,y0,x1,y1)

class Compositor:
    def __init__(self,assets):self.assets=assets;self.op_cache={}
    def plan(self,scene,time):
        result=[]
        actors=scene.actors
        def parent_for(p):
            if p.get('partbgid') is not None:
                wanted='id:'+str(p['partbgid'])
                return next((a for k,a in actors.items() if a.mode=='part' and (k==wanted or str(a.props.get('id',''))==str(p['partbgid']))),None)
            if p.get('partbg') is not None:
                wanted=str(p['partbg']).split('|')[0]
                return next((a for a in actors.values() if a.mode=='part' and str(a.props.get('storage','')).split('|')[0]==wanted),None)
            return None
        def draw(actor,parent=None):
            p=dict(actor.at(time))
            if number(p,'opacity',255)<=0 or not p.get('storage'):return
            clip=None;flags=0
            if parent is not None:
                pp=parent.at(time)
                if not pp.get('visible',1) or number(pp,'opacity',255)<=0:return
                w=number(pp,'width',300);h=number(pp,'height',300)
                left=number(pp,'left',number(pp,'center',512)-w/2);top=number(pp,'top',number(pp,'vcenter',288)-h/2)
                # Internal CharacterLayer4partbg positions are local to its
                # window. They inherit visibility/opacity and its clipping.
                if 'left' in p:p['left']=number(p,'left',0)+left
                else:p['center']=number(p,'center',w/2)+left
                if 'top' in p:p['top']=number(p,'top',0)+top
                else:p['vcenter']=number(p,'vcenter',h/2)+top
                p['opacity']=round(number(p,'opacity',255)*number(pp,'opacity',255)/255)
                clip=(round(left/4),round(24+top/4),round((left+w)/4),round(24+(top+h)/4))
                border=round(number(pp,'bordersize',40)/4)
                flags=(min(127,max(0,border)) if w<1024 else 0)|((min(127,max(0,border)) if h<576 else 0)<<7)
            elif actor.mode=='part':
                w=number(p,'width',300);h=number(p,'height',300)
                left=number(p,'left',number(p,'center',512)-w/2);top=number(p,'top',number(p,'vcenter',288)-h/2)
                clip=(round(left/4),round(24+top/4),round((left+w)/4),round(24+(top+h)/4))
                border=round(number(p,'bordersize',40)/4)
                flags=(min(127,max(0,border)) if w<1024 else 0)|((min(127,max(0,border)) if h<576 else 0)<<7)
            asset=self.assets.texture(p['storage'],p.get('effect',''),number(p,'brightness',0),number(p,'contrast',0),max(number(p,'blur',0),number(p,'xblur',0),number(p,'yblur',0)))
            cache_key=(asset['name'],actor.mode,tuple(sorted(p.items())))
            if cache_key in self.op_cache:op=self.op_cache[cache_key]
            else:
                op=descriptor(asset,actor,p)
                if len(self.op_cache)>65536:self.op_cache.clear()
                self.op_cache[cache_key]=op
            if op and clip:
                name,params=op;values=list(params);values[2]=flags
                values[9]=max(values[9],clip[0]);values[10]=max(values[10],clip[1]);values[11]=min(values[11],clip[2]);values[12]=min(values[12],clip[3])
                if values[9]>=values[11] or values[10]>=values[12]:return
                op=name,tuple(values)+clip
            if op:result.append(op)
        roots=[a for a in actors.values() if not (a.props.get('partbgid') is not None or a.props.get('partbg') is not None)]
        for actor in [scene.bg]+sorted(roots,key=lambda a:number(a.at(time),'absolute',number(a.props,'index',1000))):
            draw(actor)
            if actor.mode=='part':
                children=[a for a in actors.values() if parent_for(a.props) is actor]
                for child in sorted(children,key=lambda a:number(a.at(time),'absolute',number(a.props,'index',1000))):draw(child,actor)
        if scene.noise:
            actor=Actor({'storage':'__noise_'+str(int(time*12/1000)%6),'center':512,'vcenter':288,'opacity':scene.noise,'type':17})
            asset=self.assets.texture(actor.props['storage']);op=descriptor(asset,actor,actor.props)
            if op:result.append(op)
        return result
    def render(self,plan):
        canvas=np.full((192,256),0x8000,dtype=np.uint16)
        for name,params in plan:
            mode,opacity,flags,a,b,c,d,e,f,x0,y0,x1,y1=params[:13]
            colors,mask=self.assets.pixels(name);yy,xx=np.mgrid[y0:y1,x0:x1]
            sx=(a*xx.astype(np.int64)+b*yy+c)>>16;sy=(d*xx.astype(np.int64)+e*yy+f)>>16
            valid=(sx>=0)&(sy>=0)&(sx<colors.shape[1])&(sy<colors.shape[0]);sx=np.clip(sx,0,colors.shape[1]-1);sy=np.clip(sy,0,colors.shape[0]-1)
            col=colors[sy,sx].astype(np.uint32);old=canvas[y0:y1,x0:x1].astype(np.uint32)
            alpha=(mask[sy,sx].astype(np.uint32)*opacity+127)//255 if mask is not None else np.full(sx.shape,opacity,dtype=np.uint32)
            if flags and len(params)==17:
                lx,ly,rx,ry=params[13:];bx=flags&127;by=(flags>>7)&127
                if bx:alpha=alpha*np.clip(np.minimum(xx-lx,rx-1-xx)*255//bx,0,255)//255
                if by:alpha=alpha*np.clip(np.minimum(yy-ly,ry-1-yy)*255//by,0,255)//255
            alpha=np.where(valid,alpha,0);amount=(alpha*32+127)//255
            if mode!=13:
                channels=[]
                for shift in (0,5,10):
                    aa=((old>>shift)&31).astype(np.int32);bb=((col>>shift)&31).astype(np.int32)
                    if mode==14:v=np.minimum(31,aa+bb)
                    # KiriKiri ltPsSubtractive is Photoshop linear burn:
                    # white is neutral, blend = max(0, dest + src - 1).
                    elif mode==15:v=np.maximum(0,aa+bb-31)
                    elif mode==16:v=(aa*bb+15)//31
                    elif mode==17:v=31-((31-aa)*(31-bb)+15)//31
                    elif mode==18:v=np.where(aa<16,(2*aa*bb+15)//31,31-(2*(31-aa)*(31-bb)+15)//31)
                    elif mode==19:v=np.where(bb<16,(2*aa*bb+15)//31,31-(2*(31-aa)*(31-bb)+15)//31)
                    elif mode==20:v=np.clip((2*aa*bb+np.trunc(aa*aa*(31-2*bb)/31).astype(np.int32)+15)//31,0,31)
                    elif mode in (21,22):v=np.minimum(31,aa*31//np.maximum(1,31-bb));v=np.where(bb==31,31,v)
                    elif mode==23:v=np.maximum(0,31-(31-aa)*31//np.maximum(1,bb));v=np.where(bb==0,0,v)
                    elif mode==24:v=np.maximum(aa,bb)
                    elif mode==25:v=np.minimum(aa,bb)
                    elif mode in (26,27):v=np.abs(aa-bb)
                    elif mode==28:v=aa+bb-(2*aa*bb+15)//31
                    else:raise ValueError(mode)
                    channels.append(v.astype(np.uint32)<<shift)
                col=0x8000|channels[0]|channels[1]|channels[2]
            rb=(((old&0x7c1f)*(32-amount)+(col&0x7c1f)*amount+0x4010)>>5)&0x7c1f
            green=(((old&0x03e0)*(32-amount)+(col&0x03e0)*amount+0x0200)>>5)&0x03e0
            canvas[y0:y1,x0:x1]=rb|green|0x8000
        return canvas
    def image(self,plan):
        pixels=self.render(plan);rgb=np.stack([(pixels&31)*255//31,((pixels>>5)&31)*255//31,((pixels>>10)&31)*255//31],axis=-1).astype(np.uint8)
        return Image.fromarray(rgb)

def write_composition(path,plans,times,duration,loop_start,transition):
    names=sorted({name for plan in plans for name,_ in plan})
    if not names:names=[Assets().texture('black')['name']]
    assert len(names)<=4096
    lookup={name:i for i,name in enumerate(names)};index=[];chunks=[];unique={};offset=36+len(times)*16+len(names)*32
    max_layers=0;max_memory=0
    costs={n:json.loads((TEXTURES/(n+'.json')).read_text())['resident_bytes'] for n in names}
    extended=any(len(params)==17 for plan in plans for _,params in plan)
    layer=LAYER2 if extended else LAYER
    for time,plan in zip(times,plans):
        max_layers=max(max_layers,len(plan));assert len(plan)<=128
        payload=struct.pack('<HH',len(plan),0)+b''.join(layer.pack(lookup[name],*(params if len(params)==17 or not extended else (*params,0,0,0,0))) for name,params in plan)
        digest=hashlib.sha256(payload).digest()
        if digest not in unique:
            unique[digest]=(offset,len(payload),zlib.adler32(payload));chunks.append(payload);offset+=len(payload)
        index.append((*unique[digest],time))
        memory=sum(costs[name] for name in set(n for n,_ in plan))
        max_memory=max(max_memory,memory)
    idx=b''.join(ENTRY.pack(*entry) for entry in index)
    data=HEADER.pack(b'NMC2' if extended else b'NMC1',256,192,12,len(times),duration,loop_start,transition,len(names),zlib.adler32(idx))+idx+b''.join(n.encode().ljust(32,b'\0') for n in names)+b''.join(chunks)
    path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
    return {'name':path.stem,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'frames':len(times),'duration_us':duration,'loop_start_us':loop_start,'transition_us':transition,
            'textures':names,'max_layers':max_layers,'max_texture_bytes':max_memory,'unique_plans':len(unique)}

"""Small, explicit renderer for all visual commands in Mahoyo 1-0.ks.

Source geometry stays 1024x576. Sampling is at quarter size, letterboxed in
256x192. This is a prologue renderer, not a general KAG/TJS interpreter.
AGPL-3.0-or-later.
"""
import copy
import re
from dataclasses import dataclass, field
from functools import lru_cache

import numpy as np
from PIL import Image, ImageEnhance, ImageOps


def attributes(text):
    return dict(re.findall(r'([A-Za-z_]+)=("[^"]*"|\S+)', text))


def tuples(text):
    result, depth, start = [], 0, 0
    for i, char in enumerate(text):
        if char == '(':
            if not depth: start = i + 1
            depth += 1
        elif char == ')':
            if not depth: continue  # Surplus delimiters also occur in the shipped source.
            depth -= 1
            if not depth: result.append(text[start:i].split(','))
    assert depth == 0 and result
    return result


@dataclass
class Track:
    keys: list
    loop: bool = False
    loop_start: float = 0
    discrete: frozenset = frozenset({'visible','type','absolute','index','id','partbg','partbgid'})

    @classmethod
    def parse(cls, a, initial):
        props = [p.lstrip('-') for p in a['props'].split(',')]
        last = dict(initial)
        keys = []
        for values in tuples(a['keys']):
            assert len(values) == len(props) + 3, (a,values,props)
            for prop, value in zip(props, values[3:]):
                if value not in ('','~'):
                    try: last[prop] = float(value)
                    except ValueError: last[prop] = value
            keys.append((float(values[0]), values[2], dict(last)))
        return cls(keys, a.get('loop') == '1')

    @property
    def duration(self): return self.keys[-1][0]

    def at(self, t):
        if self.loop and t>=self.duration:
            t=self.loop_start+(t-self.loop_start)%max(1,self.duration-self.loop_start)
        for (t0, curve, a),(t1, _, b) in zip(self.keys,self.keys[1:]):
            if t < t1:
                if curve != 'l' or t1 == t0: return dict(a)
                f = max(0, (t-t0)/(t1-t0))
                return {k:(v+(b.get(k,v)-v)*f if k not in getattr(self,'discrete',()) and isinstance(v,(int,float)) and isinstance(b.get(k,v),(int,float)) else v) for k,v in a.items()}
        return dict(self.keys[-1][2])


@dataclass
class Actor:
    props: dict
    part: bool = False
    track: Track | None = None

    def at(self, ms):
        return self.track.at(ms) if self.track else self.props


@dataclass
class Scene:
    bg: str = 'black'
    actors: dict = field(default_factory=dict)
    noise: bool = False

    def clone(self): return copy.deepcopy(self)

    def settled(self):
        result = self.clone()
        for actor in result.actors.values():
            if actor.track and not actor.track.loop:
                actor.props = actor.track.at(actor.track.duration)
                actor.track = None
        return result

    def durations(self):
        return (max([a.track.duration for a in self.actors.values() if a.track and not a.track.loop]+[0]),
                max([a.track.duration for a in self.actors.values() if a.track and a.track.loop]+[600 if self.noise else 0]))


class Renderer:
    def __init__(self, resources): self.resources=resources

    @lru_cache(maxsize=64)
    def picture(self, name, effect='', contrast=100):
        im,tags = self.resources.image(name)
        im = im.copy()
        alpha=im.getchannel('A')
        if effect == 'nega': im=ImageOps.invert(im.convert('RGB')).convert('RGBA')
        elif effect.startswith('mono'):
            gray=ImageOps.grayscale(im)
            if re.fullmatch(r'mono[0-9a-fA-F]{6}',effect):
                im=ImageOps.colorize(gray, '#000000','#'+effect[4:]).convert('RGBA')
            else: im=gray.convert('RGBA')
        if contrast != 100: im=ImageEnhance.Contrast(im).enhance(contrast/100)
        im.putalpha(alpha)
        return im,tags

    def layer(self, actor, ms):
        p=actor.at(ms)
        name=p['storage'];im,tags=self.picture(name,p.get('effect',''),int(p.get('contrast',100)))
        center=float(p.get('center',512));vcenter=float(p.get('vcenter',288))
        zoomx=float(p.get('zoomx',100))/100;zoomy=float(p.get('zoomy',100))/100
        if actor.part:
            width=float(p.get('width',1024));height=float(p.get('height',576))
            z=float(p.get('srczoom',100));zx=float(p.get('srczoomx',z))/100;zy=float(p.get('srczoomy',z))/100
            left=float(p.get('srcleft',0))+(48 if im.width==1120 else 0)
            top=float(p.get('srctop',0))+(48 if im.height==672 else 0)
            # Source magnification: the sampled source window shrinks as zoom grows.
            im=im.transform((max(1,round(width/4)),max(1,round(height/4))),Image.Transform.AFFINE,
                            (4/max(zx,.01),0,left,0,4/max(zy,.01),top),Image.Resampling.BILINEAR)
            x=(center-width/2)/4;y=(vcenter-height/2)/4
        else:
            x=(center-im.width*zoomx/2-float(tags.get('centerCorrect',0))*zoomx)/4
            y=(vcenter-im.height*zoomy/2-float(tags.get('verticalCorrect',0))*zoomy)/4
            im=im.resize((max(1,round(im.width*zoomx/4)),max(1,round(im.height*zoomy/4))),Image.Resampling.BILINEAR)
        rotation=float(p.get('rotate',0))
        if rotation:
            old=im.size;im=im.rotate(-rotation,resample=Image.Resampling.BILINEAR,expand=True)
            x-=(im.width-old[0])/2;y-=(im.height-old[1])/2
        layer=Image.new('RGBA',(256,144));layer.alpha_composite(im,(round(x),round(y)))
        opacity=max(0,min(255,float(p.get('opacity',255))))
        if not p.get('visible',1): opacity=0
        if opacity!=255: layer.putalpha(layer.getchannel('A').point(lambda a:round(a*opacity/255)))
        return layer,int(float(p.get('type',13)))

    @staticmethod
    def blend(base,layer,kind):
        if kind == 13:
            base.alpha_composite(layer);return base
        a=np.asarray(base.convert('RGB'),dtype=np.float32)/255
        b=np.asarray(layer,dtype=np.float32)/255
        rgb=b[:,:,:3];alpha=b[:,:,3:4]
        if kind==14: mixed=np.minimum(1,a+rgb)
        elif kind==17: mixed=1-(1-a)*(1-rgb)
        elif kind==19: mixed=np.where(rgb<=.5,2*a*rgb,1-2*(1-a)*(1-rgb))
        else: raise ValueError(('Unsupported blend',kind))
        return Image.fromarray(np.uint8(np.clip((a*(1-alpha)+mixed*alpha)*255,0,255))).convert('RGBA')

    def frame(self, scene, ms):
        bg,_=self.picture(scene.bg)
        # Background resources have a fixed 48-pixel overscan, never fit-to-screen.
        base=bg.crop((48,48,1072,624)).resize((256,144),Image.Resampling.LANCZOS).convert('RGBA') if bg.size==(1120,672) else bg.resize((256,144)).convert('RGBA')
        for actor in sorted(scene.actors.values(),key=lambda a:float(a.at(ms).get('absolute',a.props.get('index',1000)))):
            layer,kind=self.layer(actor,ms);base=self.blend(base,layer,kind)
        if scene.noise:
            rng=np.random.default_rng(17+int(ms*12/1000))
            grain=rng.integers(0,256,(36,64),dtype=np.uint8)
            grain=Image.fromarray(grain).resize((256,144),Image.Resampling.NEAREST).convert('RGBA')
            grain.putalpha(60);base=self.blend(base,grain,17)
        canvas=Image.new('RGB',(256,192),'black');canvas.paste(base.convert('RGB'),(0,24))
        return canvas

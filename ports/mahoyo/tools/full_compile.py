"""Whole-source KAG -> PyMO compiler, explicit commands and sampled scene IR.
Never execute TJS, DLLs or game plugins. AGPL-3.0-or-later.
"""
import collections,copy,hashlib,json,math,pickle,re,struct,sys,unicodedata
from pathlib import Path
from full_scene import ROOT,WORK,Scene,Actor,decode_text,number
from prologue_scene import Track,tuples

INPUT=WORK/'input';JOBS=WORK/'jobs';RECORDS=WORK/'records'
CHART=json.loads((ROOT/'work/chart.json').read_text())
BLOCKS={b['id']:b for p in CHART['pages'] for b in p['blocks']}
ATTR=re.compile(r'([\w]+)=("(?:\\.|[^"\\])*"|\S+)')

def attrs(s):
    result={}
    for k,v in ATTR.findall(s):
        if v.startswith('"'):v=v[1:-1].replace('\\"','"')
        result[k]=v
    return result

def value(v):
    try:return float(v)
    except (ValueError,TypeError):return v

def var(s):
    s=unicodedata.normalize('NFKC',s).removeprefix('f.').removeprefix('sf.').strip('"')
    if s in ('嫌疑人选择','容疑者選択','嫌疑人選択'):s='suspect'
    return 'S_'+hashlib.sha256(s.encode()).hexdigest()[:10]

def scalar(s,variable=''):
    try:return str(round(float(s)*(10 if variable in ('chapter','_chapter') else 1)))
    except (ValueError,TypeError):return var(s)

def condition(s):
    m=re.fullmatch(r'(.+?)(>=|<=|==|!=|>|<|=)(.+)',s.strip());assert m,('Unsupported condition',s)
    lhs,op,rhs=m.groups();return var(lhs)+op.replace('==','=')+scalar(rhs,lhs)

def operate(text):
    result=[]
    for assignment in text.split(','):
        if not assignment.strip():continue
        m=re.fullmatch(r'([^=+]+)(\+=|=)(.+)',assignment.strip());assert m,assignment
        name,op,rhs=m.groups()
        if '?' in rhs:
            cond,rest=rhs.split('?',1);yes,no=rest.split(':',1);assert var(no)==var(name)
            result.append('#if '+condition(cond)+',set '+var(name)+','+scalar(yes,name))
        else:result.append(('#add ' if op=='+=' else '#set ')+var(name)+','+scalar(rhs,name))
    return result

def source_path(name):
    found=list((ROOT/'work/resources/data/scenario').glob(name)) or list((ROOT/'work/resources/启动游戏/sub').glob(name))
    assert len(found)==1,(name,found)
    return found[0]

def actor_key(a):
    prefix=''
    if 'partbgid' in a:prefix='parent:id:'+str(a['partbgid'])+'/'
    elif 'partbg' in a:prefix='parent:img:'+str(a['partbg']).split('|')[0]+'/'
    if 'id' in a:return prefix+'id:'+str(a['id'])
    return prefix+'img:'+a.get('storage','').split('|')[0]

def audio_prefix(index):return ('BG','SE','VO','A3','A4','A5','A6')[index]

def parse_track(a,initial):
    props=[p.lstrip('-') for p in a['props'].split(',')];last=dict(initial);keys=[]
    for row in tuples(a['keys']):
        while len(row)<len(props)+3:row.append('')
        # The original plugin reads only the declared property count.
        for key,val in zip(props,row[3:]):
            if val not in ('','~'):last[key]=value(val)
        keys.append((float(row[0]),row[2],dict(last)))
    if not keys[0][0]==0:keys.insert(0,(0,'n',dict(initial)))
    return Track(keys,'loop' in a,float(a.get('loop') or 0),
                 Track.__dataclass_fields__['discrete'].default | frozenset(p[1:] for p in a['props'].split(',') if p.startswith('-')))

class Compiler:
    def __init__(self,name,index,initial=None):
        self.name=name;self.index=index;self.prefix=f's{index:03d}'
        self.front=copy.deepcopy(initial) if initial else Scene();self.back=copy.deepcopy(self.front)
        self.back_dirty=False;self.front_dirty=False;self.pending_fade=0
        self.outputs={};self.lines=[];self.text=[];self.dialogue=[];self.jobs=[];self.commands=collections.Counter()
        self.notes=collections.Counter();self.audio=set();self.labels={};self.page='init';self.part=0;self.events=0;self.wait_serial=0
        self.credits=[];self.visible_expected=[];self.motions=None
        self.se_slots={};self.se_round=0

    def put(self,s):self.lines.append(s)
    def wait(self,flag):
        self.wait_serial+=1;k=f'w{self.wait_serial}'
        self.lines += ['#label '+k,f'#if {flag}=0,goto {k}x','#wait 16','#goto '+k,'#label '+k+'x']
    def page_file(self,page):return self.prefix+'/'+self.labels.get(page,page)
    def new_page(self,label):
        self.flush_text()
        key='p'+hashlib.sha256(label.encode()).hexdigest()[:8]
        self.labels[label]=key
        if self.lines:self.put('#change '+self.prefix+'/'+key);self.outputs[self.page]=self.lines
        self.page=key;self.lines=[]
    def flush_text(self):
        raw=''.join(self.text);self.text=[]
        if not raw.strip():return
        raw=raw.replace(',','，').replace('\r','');raw=re.sub(r'\n[\u3000 \t]*\n+','\n',raw)
        raw=re.sub(r'[\u3000 \t]*\n[\u3000 \t]*','\n',raw).strip()
        if not raw:return
        self.put('#set NMS_TEXT_OFF,0');self.put('#say '+raw.replace('\n','\\n'))
        self.dialogue.append(raw)
    def sync(self,allow_back=False):
        if self.back_dirty and allow_back:
            self.front,self.back=self.back,self.front;self.back_dirty=False;self.front_dirty=True
        if self.front_dirty:self.emit(self.pending_fade);self.pending_fade=0
    def emit(self,fade=0,blocking=False):
        self.flush_text();self.events+=1
        scene=copy.deepcopy(self.front);motion,loop=scene.durations();intro=round(max(fade,motion));loop=round(loop)
        # Static holds also use a one-frame tail: save/load keeps their scene identity.
        if not loop:loop=100
        signature=hashlib.sha256(pickle.dumps((scene,intro,loop,fade),protocol=4)).hexdigest()[:20]
        name='mh_'+signature
        motions=[(a.mode,a.props.get('storage','').split('|')[0],[(t,curve,{k:v for k,v in props.items() if k not in ('storage','effect','contrast','brightness','visible')}) for t,curve,props in a.track.keys])
                 for a in scene.all() if a.track]
        key=int(hashlib.sha256(repr(motions).encode()).hexdigest()[:7],16) if motions else 0
        self.jobs.append({'name':name,'scene':scene,'intro_ms':intro,'loop_ms':loop,'fade_ms':int(fade),'source':self.name,'page':self.page})
        self.lines += [f'#set NMS_CARRY_KEY,{key}',f'#set NMS_FADE_MS,{int(fade)}',f'#anime_on @FRAMES_{name}@,{name},0,0,83,1',f'#bg {name},BG_NOFADE,0']
        self.front_dirty=False
        if blocking and fade:self.wait('NMS_FADE_BUSY')
    def target(self,a,default='back',preback=False):
        page=a.get('page',default)
        if page=='back':
            if preback and a.get('preback','1')!='0':self.back=copy.deepcopy(self.front)
            self.back_dirty=True;return self.back
        self.front_dirty=True;return self.front
    def find(self,scene,a,allow_none=False):
        if a.get('layer')=='base':return 'base',scene.bg
        key=actor_key(a)
        if key in scene.actors:return key,scene.actors[key]
        name=a.get('storage','');base=name.split('|')[0]
        scope=lambda p:(str(p.get('partbgid','')),str(p.get('partbg','')))
        candidates_in_scope=[(k,v) for k,v in scene.actors.items() if scope(v.props)==scope(a)]
        for k,actor in candidates_in_scope:
            if actor.props.get('storage','').split('|')[0]==base and base:return k,actor
        prefix=re.match(r'[^0-9a-z]+',base)
        if prefix:
            candidates=[(k,v) for k,v in candidates_in_scope if v.props.get('storage','').startswith(prefix[0])]
            if candidates:
                distance=re.search(r'\([^)]*\)',base)
                if distance:
                    exact=[x for x in candidates if distance[0] in x[1].props.get('storage','')]
                    if exact:candidates=exact
                return candidates[-1]
        if allow_none:return key,None
        # A script can be entered through the chapter browser without its caller's
        # staging layers. Reconstruct from the matching named sprite where possible.
        if name:
            self.notes['reconstructed_named_actor']+=1
            actor=Actor({'storage':name,'center':512,'vcenter':288,'opacity':255,'type':13,'index':1000})
            scene.actors[key]=actor;return key,actor
        raise ValueError(('Missing id-only actor',self.name,self.page,a,list(scene.actors)))
    def transition(self,a):
        self.front,self.back=self.back,self.front;self.back_dirty=False;self.front_dirty=True
        fade=round(number(a,'time',600))
        if a.get('textoff','1')!='0':self.put('#set NMS_TEXT_OFF,1')
        self.emit(fade,a.get('nowait')!='1')
    def gain(self,index,volume,ms=0,stop=False):
        p=audio_prefix(index)
        self.lines += [f'#set NMS_{p}_TARGET,{round(volume*10)}',f'#set NMS_{p}_MS,{int(ms)}',f'#set NMS_{p}_STOP,{int(stop)}',f'#add NMS_{p}_SEQ,1']
    def sound(self,index,name,volume=100,delay=0,loop=False,fade=0):
        if not name:return
        self.audio.add(('bgm' if index==0 else 'voice' if index==2 else 'se',name))
        if fade:self.put(f'#set NMS_{audio_prefix(index)}_NOW,0')
        self.gain(index,volume,fade)
        self.put(f'#set NMS_{audio_prefix(index)}_DELAY,{int(delay)}')
        if index not in (0,2):
            self.put(f'#set NMS_SE_SLOT,{index}')
            self.put(f'#set NMS_{audio_prefix(index)}_LOOP,{int(loop)}')
            self.put(f'#set NMS_{audio_prefix(index)}_ID,{int(hashlib.sha256(name.encode()).hexdigest()[:7],16)}')
        self.put('#'+('bgm' if index==0 else 'vo' if index==2 else 'se')+' '+name+(f',{int(loop)}' if index!=2 else ''))
    def effect_slot(self,name,loop=False):
        slots=[1,3,4,5,6]
        if name in self.se_slots:return self.se_slots[name][0]
        loops={slot for slot,isloop in self.se_slots.values() if isloop}
        candidates=[s for s in slots if s not in loops] or slots
        slot=candidates[0] if loop else candidates[self.se_round%len(candidates)]
        self.se_round+=1;self.se_slots={n:v for n,v in self.se_slots.items() if v[0]!=slot}
        self.se_slots[name]=(slot,loop);return slot
    def command(self,cmd,a,raw=''):
        self.commands[cmd]+=1
        if cmd in ('r','rf'):self.text.append('\n');return
        if cmd=='ruby':
            # Numeric char is a following-text character count. A string char
            # is the displayed base text and must survive tag removal.
            base=a.get('char','')
            if base and not re.fullmatch(r'-?\d+',base):
                annotation=a.get('text','')
                text=base+('（'+annotation+'）' if annotation and annotation!=base else '')
                self.text.append(text);self.visible_expected.append(text)
            return
        if cmd in ('pg','p','l'):
            if cmd!='l':self.flush_text()
            return
        self.flush_text()
        istrans=any(k in a for k in ('time','rule','vague'))
        if cmd=='bg' or (cmd=='image' and a.get('layer')=='base'):
            s=self.target(a)
            if a.get('noclear','0')!='1':s.actors.clear()
            s.bg=Actor({k:value(v) for k,v in a.items() if k not in ('page','time','nowait','noclear','rule','textoff')},'bg')
            s.noise=0
            if a.get('page')!='back' and istrans:self.transition(a)
        elif cmd in ('fg','infg','partbg'):
            # PartBgPlugin copies the visible page before a timed insertion
            # when noclear is false. Otherwise successive panels alternate
            # against an older back page and retain unrelated staging layers.
            preback=istrans and (cmd!='partbg' or a.get('noclear','0')!='1')
            if a.get('partbgid') is not None or a.get('partbg') is not None:preback=False
            s=self.target(a,preback=preback)
            defaults={'storage':a.get('storage',''),'center':512,'vcenter':288,'opacity':255,'visible':1,'type':13,'index':1000}
            defaults.update({k:value(v) for k,v in a.items() if k not in ('page','time','rule','nowait')})
            actor=Actor(defaults,'part' if cmd=='partbg' else 'fg');s.actors[actor_key(a)]=actor
            if cmd=='partbg' and a.get('bgstorage'):s.bg=Actor({'storage':a['bgstorage']},'bg')
            if cmd=='infg':
                target=copy.deepcopy(defaults);start=copy.deepcopy(defaults);start['opacity']=0
                start['center']-=number(a,'mx',0);start['vcenter']-=number(a,'my',0)
                actor.track=Track([(0,'l',start),(number(a,'time',600),'n',target)])
            if a.get('page')!='back' and istrans:self.transition(a)
        elif cmd in ('chgfg','chgpartbg','clfg','clpartbg','outfg'):
            s=self.target(a,default='fore' if cmd=='outfg' else 'back',preback=istrans)
            oldpage=self.front if s is self.back else s
            key,actor=self.find(oldpage,a,allow_none=cmd.startswith('cl'))
            if cmd.startswith('cl'):
                if not a.get('storage') and not a.get('id'):
                    s.actors.clear()
                else:s.actors.pop(key,None)
            else:
                if not actor:raise ValueError((cmd,a))
                actor=copy.deepcopy(actor);s.actors[key]=actor
                if cmd=='outfg':
                    start=dict(actor.props);end=dict(start);end['opacity']=0
                    end['center']=number(end,'center',512)+number(a,'mx',0);end['vcenter']=number(end,'vcenter',288)+number(a,'my',0)
                    actor.track=Track([(0,'l',start),(number(a,'time',600),'n',end)])
                else:
                    actor.props.update({k:value(v) for k,v in a.items() if k not in ('time','page','rule','nowait')})
                    if actor.track:
                        for _,_,p in actor.track.keys:p['storage']=a.get('storage',p.get('storage'))
            if a.get('page')!='back' and istrans and s is self.back:self.transition(a)
        elif cmd in ('fgact','partbgact','bgact'):
            s=self.target(a,default='fore')
            if cmd=='bgact':actor=s.bg;key='base'
            else:
                key,actor=self.find(s,a,allow_none=True)
                if actor is None:
                    actor=Actor({'storage':a.get('storage',''),'center':512,'vcenter':288,'opacity':255,'visible':1,'type':13,'index':1000},'part' if cmd=='partbgact' else 'fg');s.actors[key]=actor
            actor.track=parse_track(a,actor.props)
            actor.props=actor.track.at(0)
        elif cmd in ('movefg','movepartbg','layopt','action'):
            s=self.target(a,default='fore');key,actor=self.find(s,a)
            start=dict(actor.props);end=dict(start)
            ignored={'textoff','page','time','accel','storage','module','nonstop','rule'}
            end.update({k:value(v) for k,v in a.items() if k not in ignored})
            if cmd=='action':
                start['center']=number(a,'startx',number(start,'center',512));start['vcenter']=number(a,'starty',number(start,'vcenter',288))
                end['center']=number(a,'x',number(start,'center',512));end['vcenter']=number(a,'y',number(start,'vcenter',288))
            if number(a,'time',0)>0:actor.track=Track([(0,'l',start),(number(a,'time',0),'n',end)])
            else:actor.props=end;actor.track=None
        elif cmd=='trans':self.transition(a)
        elif cmd=='backlay':self.back=copy.deepcopy(self.front);self.back_dirty=True
        elif cmd=='clall':
            s=self.target(a);s.actors.clear()
        elif cmd in ('stopaction','removeaction'):
            for scene in (self.front,self.back):
                if a.get('storage') or a.get('id'):
                    _,actor=self.find(scene,a,allow_none=True)
                    actors=[actor] if actor else []
                else:actors=scene.all()
                for actor in actors:
                    if actor.track:
                        actor.props=actor.track.at(actor.track.duration if not actor.track.loop else 0);actor.track=None
            # Next authored visual operation supplies the frozen endpoint; do not
            # restart a transition merely for a source cleanup command.
        elif cmd in ('wact','wm','wt','stoptrans','wb'):
            self.sync();self.wait('NMS_BUSY' if cmd in ('wact','wm') else 'NMS_FADE_BUSY')
            if cmd in ('wact','wm'):
                self.front.finish();self.back.finish()
        elif cmd=='wait':
            self.sync();self.put('#wait '+str(round(number(a,'time',0))))
        elif cmd in ('textoff','texton'):
            self.sync();self.put('#set NMS_TEXT_OFF,'+('1' if cmd=='textoff' else '0'))
            if cmd=='textoff' and number(a,'time',0)>0:self.put('#wait '+str(round(number(a,'time',0))))
        elif cmd in ('play','xchgbgm','se','seloop'):
            self.sync();loop=cmd in ('play','xchgbgm','seloop') or a.get('loop')=='1'
            i=0 if cmd in ('play','xchgbgm') else self.effect_slot(a.get('storage',''),loop)
            self.sound(i,a.get('storage',''),number(a,'volume',100),number(a,'delay',0),loop,number(a,'time',0))
            if cmd=='xchgbgm':self.notes['overlap_bgm_crossfade_simplified']+=1
        elif cmd in ('playstop','sestop','fadebgm','fadese','playpause','playresume'):
            self.sync();effects=cmd in ('sestop','fadese')
            target=number(a,'volume',100 if cmd=='playresume' else 0)
            slots=([self.se_slots[a['storage']][0]] if a.get('storage') in self.se_slots else [1,3,4,5,6]) if effects else [0]
            for i in slots:self.gain(i,target,number(a,'time',0),cmd in ('playstop','sestop'))
            if cmd=='sestop':self.se_slots={n:v for n,v in self.se_slots.items() if v[0] not in slots}
            if cmd in ('playpause','playresume'):self.notes['audio_pause_gain_only']+=1
        elif cmd=='seact':
            self.sync()
            for row in tuples(a['keys']):
                if len(row)>2 and row[1]=='play' and row[2]:self.sound(self.effect_slot(row[2],False),row[2],float(row[4] or 100) if len(row)>4 else 100,float(row[0] or 0),False,float(row[3] or 0) if len(row)>3 else 0)
                elif len(row)>1 and row[1] in ('stop','fade','volume'):self.gain(1,float(row[3] or 0),float(row[2] or 0),row[1]=='stop')
                else:self.notes['sound_pan_key_simplified']+=1
        elif cmd in ('noise','noiseact'):
            s=self.target(a,default='fore');s.noise=round(number(a,'opacity',50))
            if cmd=='noiseact':self.notes['noise_envelope_simplified']+=1
        elif cmd=='stopnoise':
            self.front.noise=self.back.noise=0
        elif cmd in ('quake','shock','shake','swing'):
            self.sync();self.put('#quake '+str(max(1,min(10,round(max(number(a,'hmax',number(a,'vmax',3)),number(a,'vmax',3)))))))
            self.notes['native_shake_substitution']+=1
        elif cmd in ('haze','stophaze','stopquake','stopswing','bindbg','beginfallnote','fallnoteopt','endfallnote','focusline','clearfocusline','stopfocusline'):
            self.notes[cmd+'_simplified']+=1
        elif cmd in ('dispclock','tickclock'):
            self.notes['story_clock']+=1
            s=self.target({'page':'fore'},'fore');s.actors['__clock']=Actor({'storage':'__clock_'+str(int(number(a,'h',0)))+'_'+str(int(number(a,'m',0))),'center':512,'vcenter':288,'index':7000})
        elif cmd=='staffrollinit':self.credits=[]
        elif cmd=='staffrolltext':self.credits.append(a.get('text',''))
        elif cmd=='staffrollstart':
            self.sync();self.jobs.append({'special':'credits','source':self.name,'name':'mh_cr_'+self.prefix,'texts':self.credits,'duration_ms':round(number(a,'time',180000))})
            name='mh_cr_'+self.prefix
            self.lines += ['#set NMS_TEXT_OFF,1','#set NMS_CARRY_KEY,0','#set NMS_FADE_MS,0',f'#anime_on @FRAMES_{name}@,{name},0,0,83,1',f'#bg {name},BG_NOFADE,0']
        elif cmd=='wstaffroll':self.wait('NMS_BUSY')
        elif cmd=='staffrolluninit':
            self.wait('NMS_BUSY');self.put('#anime_off')
        elif cmd in ('call','return'):
            if cmd=='call':assert a.get('target')=='*tladata',(self.name,a)
            else:self.sync();self.put('#ret')
        elif cmd in ('position','visibleframe','invisibleframe','font','deffont','resetfont','italic','beginploy','ploysay','endploy','pauseploy','resumeploy','cm','cm4pg','setdefaultmessageaction','resetdefaultmessageaction','autocache','cancelskip','cancelautomode','clickskip','pauseautomode','resumeautomode','history','lockquickmenu','staffrollsetting','link','endlink'):
            if cmd in ('cm','cm4pg'):self.put('#set NMS_TEXT_OFF,1')
            self.notes[cmd+'_layout_or_policy']+=1
        elif cmd in ('endif','else'):
            self.notes['orphan_original_control_tag']+=1
        elif cmd=='eval':
            self.notes['non_story_eval_omitted']+=1
        else:raise ValueError(('Unimplemented source command',self.name,self.page,cmd,a,raw))
    def prose(self,line):
        offset=0
        for match in re.finditer(r'\[([^\]]*)\]',line):
            segment=line[offset:match.start()]
            if segment:self.sync(True);self.text.append(segment);self.visible_expected.append(segment)
            tag=match[1];parts=tag.split(None,1);cmd=parts[0] if parts else ''
            if cmd in ('heart','ageage','swel','eywz','ansz','ingz'):
                self.notes['decorative_inline_'+cmd]+=1
            elif cmd:self.command(cmd,attrs(tag),tag)
            offset=match.end()
        if offset<len(line):self.sync(True);self.text.append(line[offset:]);self.visible_expected.append(line[offset:])
        self.text.append('\n')
    def compile(self):
        s=decode_text(source_path(self.name).read_bytes());body=re.split(r'(?m)^\*tladata\s*$',s,1)[0]
        in_script=False
        for line in body.splitlines():
            line=line.strip().replace('\x7f','')
            if not line or line.startswith(';'):continue
            if line=='@iscript':in_script=True;continue
            if line=='@endscript':in_script=False;continue
            if in_script:continue
            if line.startswith('*'):self.new_page(line[1:].split('|')[0]);continue
            if line.startswith('@'):
                parts=line[1:].split(None,1)
                if parts:self.command(parts[0],attrs(line),line)
            else:self.prose(line)
        self.flush_text()
        if not self.lines or self.lines[-1]!='#ret':self.sync();self.put('#ret')
        self.outputs[self.page]=self.lines
        norm=lambda t:re.sub(r'\s+','',t).replace(',','，')
        expected=norm(''.join(self.visible_expected));actual=norm(''.join(self.dialogue))
        assert expected==actual,(self.name,len(expected),len(actual))
        self.front.finish()
        return {'source':self.name,'prefix':self.prefix,'outputs':self.outputs,'labels':self.labels,'entry':next(iter(self.outputs)),
                'jobs':self.jobs,'audio':sorted(self.audio),'commands':dict(self.commands),'notes':dict(self.notes),
                'dialogue_characters':len(expected),'dialogue_sha256':hashlib.sha256(expected.encode()).hexdigest(),'text_exact':True,'end_scene':self.front}

def main():
    INPUT.mkdir(parents=True,exist_ok=True);JOBS.mkdir(parents=True,exist_ok=True);RECORDS.mkdir(parents=True,exist_ok=True)
    survey=json.loads((ROOT/'work/full-command-survey.json').read_text());names=survey['scripts']
    special={'opening.ks','sp2.ks','teatime.ks'};results=[];initial=None
    for i,name in enumerate(names):
        if name in special:
            result={'source':name,'prefix':f's{i:03d}','special':True};results.append(result);continue
        c=Compiler(name,i,initial if name[:1].isdigit() else None)
        result=c.compile();initial=result.pop('end_scene')
        tmp=JOBS/(c.prefix+'.tmp');tmp.write_bytes(pickle.dumps(result,protocol=4));tmp.replace(JOBS/(c.prefix+'.pkl'))
        small={k:v for k,v in result.items() if k not in ('jobs','outputs')};small['events']=len(result['jobs'])
        (RECORDS/(c.prefix+'.json')).write_text(json.dumps(small,ensure_ascii=False,indent=2));results.append(small)
        print('COMPILED',name,'pages',len(result['outputs']),'chars',result['dialogue_characters'],'scenes',len(result['jobs']),flush=True)
    (WORK/'compile-index.json').write_text(json.dumps(results,ensure_ascii=False,indent=2))
    print('ALL SOURCE TEXT COMPILED',len(results),sum(r.get('dialogue_characters',0) for r in results),flush=True)

if __name__=='__main__':main()

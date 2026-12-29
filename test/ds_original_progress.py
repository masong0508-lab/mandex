#!/usr/bin/env python3
"""Play an original-game DS ROM using public controls; never write RAM.

Requires the matching ARM9 symbol map, built with MX_DS_SYMBOLS. The caller
must establish that the symbols and ROM describe the same executable. Only
keypad and touch input drive gameplay. Memory reads observe results/timing.
`reload` uses an unchanged earned battery; `migrate` explicitly imports a
synthetic older 480-contract save and makes no earned-playthrough claim.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import struct
import subprocess
import zlib

ROOT = Path(__file__).resolve().parents[1]
DS_HZ = 59.826


def digest(data):
    return hashlib.sha256(data).hexdigest()


def decode_save(data):
    if data[:5] != b'MXS1\x04':
        raise AssertionError('Expected a v4 native save')
    count = int.from_bytes(data[5:7], 'little')
    size = 78 + 5 * count
    record = data[:size]
    assert len(record) == size
    assert zlib.crc32(record[:-4]) == int.from_bytes(record[-4:], 'little')
    best_at = 72 + count
    return dict(records=count, size=size, stars=list(record[67:67+count]),
                best=list(struct.unpack_from('<'+'I'*count, record, best_at)),
                counters=list(struct.unpack_from('<15I', record, 7)),
                achievement_bits=int.from_bytes(record[67+count:71+count], 'little'),
                outfit=record[71+count], options=list(record[-6:-4]))


class Session:
    def __init__(self, args):
        self.args = args
        self.out = args.output.resolve()
        self.out.mkdir(parents=True, exist_ok=False)
        self.config = self.out / 'config' / 'desmume'
        self.config.mkdir(parents=True)
        self.rom = self.out / 'original.nds'
        shutil.copyfile(args.rom, self.rom)
        self.battery = self.config / 'original.dsv'
        self.source_battery = args.battery.read_bytes() if args.battery else None
        if self.source_battery is not None:
            self.battery.write_bytes(self.source_battery)
        os.environ['XDG_CONFIG_HOME'] = str(self.out / 'config')
        os.environ['SDL_VIDEODRIVER'] = 'dummy'
        os.environ['SDL_AUDIODRIVER'] = 'dummy'
        from desmume.controls import Keys, keymask
        from desmume.emulator import DeSmuME
        self.keys = {n: keymask(getattr(Keys, 'KEY_'+n)) for n in
                     ('A','B','X','Y','UP','DOWN','LEFT','RIGHT','L','R','START','SELECT')}
        self.sym = {parts[2]: int(parts[0], 16) for line in args.symbols.read_text().splitlines()
                    if len(parts := line.split()) == 3}
        for name in ('world', 'frame', 'stats', 'app'):
            assert name in self.sym, 'Missing symbol '+name
        probe = self.out / 'layout'
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-DMX_FIXED',
                        '-I'+str(ROOT/'core'), str(ROOT/'test/ds_progress_layout.c'),
                        '-o', str(probe)], check=True)
        self.off = json.loads(subprocess.check_output([probe]))
        (self.out/'layout.json').write_text(json.dumps(self.off, indent=2)+'\n')
        self.emu = DeSmuME()
        self.refreshes = 0
        self.polls = []
        self.inputs = []
        self.last_keys = None
        self.last_frame = None
        self.last_refresh = None
        self.collect = False
        self.emu.open(str(self.rom))
        for _ in range(1200):
            self.advance(0)
            if self.word('frame') > 2 and self.value('man.mode') == 1:
                break
        else:
            raise AssertionError('The production ROM did not reach its title')
        self.poll(0, 5)

    def word(self, symbol):
        addr = self.sym[symbol]
        return self.emu.memory.read(addr, addr, 4, True)

    def value(self, name, size=4):
        if name.startswith('man.'):
            offset = self.off['MxWorld.man'] + self.off['MxMan.'+name[4:]]
        else:
            offset = self.off['MxWorld.'+name]
        addr = self.sym['world'] + offset
        return self.emu.memory.read(addr, addr, size, size==4)

    def progress(self):
        total = self.off['levels']+self.off['contracts']
        addr = self.sym['stats']+self.off['MxStats.stars']
        stars = list(self.emu.memory.read(addr, addr+total, 1, False))
        addr = self.sym['stats']+self.off['MxStats.best']
        best = self.emu.memory.read(addr, addr+total*4, 4, False)
        return dict(stars=stars, best=best)

    def stats_bytes(self):
        at=self.sym['stats']
        return bytes(self.emu.memory.read(at,at+self.off['sizeof_MxStats'],1,False))

    def state(self):
        fields = ('level','state','men','score','ntargets','pw_sel','collapse',
                  'substeps','stat_cells','walk','nofight','time')
        d = {k: self.value(k) for k in fields}
        assert 0 <= d['ntargets'] <= 20
        d['man'] = {k: self.value('man.'+k) for k in ('mode','x','y','vx','vy','wt','stun')}
        for k in ('x','y','vx','vy','wt','stun'):
            d['man'][k] /= 4096
        d['targets'] = []
        for i in range(d['ntargets']):
            at = self.sym['world']+self.off['MxWorld.targets']+i*self.off['sizeof_MxTarget']
            target = {}
            for k in ('x','y','alive','kind','hp'):
                addr = at+self.off['MxTarget.'+k]
                size = 4 if k in ('x','y') else 1
                v = self.emu.memory.read(addr,addr,size,size==4)
                target[k] = v/4096 if size==4 else v
            d['targets'].append(target)
        d['alive'] = sum(t['alive'] != 0 for t in d['targets'])
        d['refreshes'] = self.refreshes
        d['completed_renders'] = self.word('frame')-1
        d['app'] = self.word('app')
        return d

    def advance(self, keys=0, frames=1):
        if keys != self.last_keys:
            self.inputs.append(dict(refresh=self.refreshes, keys=keys))
            self.last_keys = keys
        self.emu.input.keypad_update(keys)
        for _ in range(frames):
            self.emu.cycle(with_joystick=False)
            self.refreshes += 1
            frame = self.word('frame')
            if self.collect and frame != self.last_frame:
                s = self.state()
                gap = None if self.last_refresh is None else self.refreshes-self.last_refresh
                self.polls.append(dict(refresh=self.refreshes, frame=frame-1,
                                       gap_refreshes=gap, time=s['time'],
                                       mode=s['man']['mode'], alive=s['alive'],
                                       cells=s['stat_cells'], score=s['score']))
                self.last_refresh = self.refreshes
            self.last_frame = frame

    def poll(self, keys=0, count=1):
        initial = self.word('frame')
        for _ in range(1200):
            self.advance(keys)
            if self.word('frame') >= initial+count:
                return
        raise AssertionError('Input loop stopped: '+json.dumps(self.state()))

    def tap(self, name):
        self.poll(self.keys[name], 2)
        self.poll(0, 2)

    def touch(self, x, y):
        self.inputs.append(dict(refresh=self.refreshes, touch=[x,y]))
        self.emu.input.touch_set_pos(x,y)
        self.poll(0,2)

    def release_touch(self):
        self.inputs.append(dict(refresh=self.refreshes, touch=None))
        self.emu.input.touch_release()
        self.poll(0,2)

    def capture(self, name):
        data = self.state()
        (self.out/(name+'.json')).write_text(json.dumps(data,indent=2)+'\n')
        self.emu.screenshot().save(self.out/(name+'.png'))
        print(name,json.dumps(data),flush=True)

    def select_final(self):
        for key in ('SELECT','UP','RIGHT','RIGHT','RIGHT'):
            self.tap(key)
        assert self.value('level') == 1613
        assert self.value('ntargets') == 9
        self.capture('summit-selected')

    def launch(self):
        # Visible lower-screen inventory: Breaker, then Quake, then Splat.
        stock = [self.emu.memory.read(self.sym['world']+self.off['MxWorld.pw_left']+4*i,
                                      self.sym['world']+self.off['MxWorld.pw_left']+4*i,4,True)
                 for i in range(7)]
        for power,xy in ((6,(220,180)),(5,(170,180)),(3,(220,158))):
            if stock[power]:
                self.touch(*xy);self.release_touch()
                assert self.value('pw_sel') == power
                break
        self.touch(64,125)
        self.touch(20,121)  # approximately (-11,-1) cells from the sling
        self.release_touch()
        assert self.value('man.mode') != 1, 'Public sling drag did not launch'

    def earn(self):
        assert not any(self.progress()['stars']), 'Earned run must start with fresh progress'
        for k in ('X','A','B'):
            self.tap(k)
        assert self.value('collapse') == 1
        self.select_final()
        self.tap('A')
        assert self.word('app') == 1
        self.capture('summit-start')
        self.collect = True
        self.launch()
        started = self.value('time')
        direction = 1
        previous_alive = 9
        shots = 1
        for _ in range(18000):
            s = self.state()
            if s['state'] != 0:
                break
            if s['alive'] != previous_alive:
                previous_alive=s['alive'];self.capture('remaining-'+str(previous_alive))
            mode=s['man']['mode']
            if mode == 1 and s['man']['stun'] <= 0:
                self.launch();shots+=1
                continue
            keys=0
            if mode == 5:
                if s['man']['x'] > 116:direction=-1
                if s['man']['x'] < 28:direction=1
                keys=self.keys['RIGHT' if direction>0 else 'LEFT']|self.keys['B']
                tick=(s['time']-started)//68
                if tick%120<60:keys|=self.keys['A']
            self.poll(keys)
        self.poll(0,8)
        self.capture('earned-result')
        assert self.value('state') == 1, 'Final job did not reach a genuine win'
        progress=self.progress()
        assert progress['stars'][1613] > 0 and progress['best'][1613] > 0
        assert all(star==0 for star in progress['stars'][:1613])
        return dict(status='passed', origin='Fresh save; no restored progress or memory writes',
                    shots=shots, final_star=progress['stars'][1613], final_best=progress['best'][1613],
                    final_state=self.state())

    def reload(self):
        before=decode_save(self.source_battery)
        assert before['records']==1614 and before['stars'][1613]>0
        progress=self.progress()
        assert progress['stars']==before['stars'] and progress['best']==before['best']
        self.select_final()
        self.capture('earned-reloaded')
        return dict(status='passed', origin='Unchanged earned battery, independent emulator process',
                    final_star=progress['stars'][1613],final_best=progress['best'][1613],
                    source_battery_sha256=digest(self.source_battery))

    def migrate(self):
        before=decode_save(self.source_battery)
        assert before['records']==1590
        progress=self.progress()
        assert progress['stars'][:1590]==before['stars']
        assert progress['best'][:1590]==before['best']
        assert progress['stars'][1590:]==[0]*24 and progress['best'][1590:]==[0]*24
        # Two ordinary option edits trigger a real current writer while
        # restoring the starting option. No mission result is manufactured.
        for _ in range(2):
            for k in ('X','A','B'):self.tap(k)
        self.select_final()
        self.capture('migration-final-empty')
        return dict(status='passed',origin='Synthetic restored 480-contract starting fixture; not earned play',
                    old_records=1590,new_records=1614,old_payload_bytes=before['size'],
                    source_battery_sha256=digest(self.source_battery))

    def replay_value(self,field):
        addr=self.sym['replay']+self.off['MxReplay.'+field]
        return self.emu.memory.read(addr,addr,4,True)

    def replay_control(self,action):
        if self.args.replay_touch:
            xy={'entry':(64,14),'speed':(64,180),'again':(64,180),'exit':(192,180)}[action]
            self.touch(*xy)
            self.release_touch()
        else:
            self.tap('B' if action=='exit' else 'X')

    def replay(self):
        assert not any(self.progress()['stars'])
        self.tap('A')
        if self.word('app')==3:self.tap('START')
        for _ in range(1200):
            if self.word('app')==1:break
            self.poll(0)
        assert self.word('app')==1 and self.value('level')==0
        shots=0
        flying_polls=0
        for _ in range(8000):
            if self.value('state')!=0:break
            if self.value('man.mode')==1 and self.value('man.stun')<=0:
                angle=math.radians((18,26,34,22,44,30)[shots%6])
                self.touch(64,125)
                self.touch(int(64-46*math.cos(angle)),int(125+46*math.sin(angle)))
                self.release_touch();shots+=1;flying_polls=0
            if self.value('man.mode')==2:
                flying_polls+=1
                if shots==2 and flying_polls==18:self.tap('A')
            self.poll(0)
        assert self.value('state')==1, 'Public starting-level shots did not win'
        self.poll(0,50)
        self.capture('replay-earned-result')
        before=self.progress()
        assert before['stars'][0]>0
        # The tape stops at the awarded outcome. Existing result-scene
        # rubble can add display-only score afterward; the fresh win's
        # persisted best is the independent oracle for its winning tick.
        live_score=before['best'][0]
        display_score=self.value('score')
        stats_before=self.stats_bytes()
        (self.out/'battery-before-entry.dsv').write_bytes(self.battery.read_bytes())
        self.replay_control('entry');assert self.replay_value('playing')==1
        self.replay_battery=self.battery.read_bytes()
        (self.out/'battery-before-replay.dsv').write_bytes(self.replay_battery)
        # Entry flushes pending counters from the real completed attempt.
        # Prove they are exactly the counters present before Replay began.
        assert decode_save(self.replay_battery)['counters']==list(struct.unpack_from('<15I',stats_before))
        assert self.stats_bytes()==stats_before
        self.capture('replay-1x')
        for speed,name in ((1,'half'),(2,'quarter'),(0,'normal')):
            self.replay_control('speed');assert self.replay_value('speed')==speed
            self.capture('replay-'+name)
        for key in ('Y','SELECT','START','A','R'):
            self.tap(key);assert self.replay_value('playing')==1
        for _ in range(16000):
            if self.replay_value('ended'):break
            self.poll(0)
        assert self.replay_value('ended') and not self.replay_value('truncated')
        # Let the existing results animation settle while the replay world
        # remains frozen. This also catches credits leaking after the end.
        self.poll(0,90)
        assert self.value('state')==1 and self.value('score')==live_score
        assert self.progress()==before
        assert self.stats_bytes()==stats_before
        self.capture('replay-complete')
        self.replay_control('again');assert self.replay_value('playing') and not self.replay_value('ended')
        self.replay_control('exit');assert not self.replay_value('playing') and self.word('app')==0
        assert self.progress()==before
        assert self.stats_bytes()==stats_before
        self.capture('replay-exited')
        return dict(status='passed',origin='Fresh public-input win and replay; no RAM writes',
                    replay_controls='touch' if self.args.replay_touch else 'keypad',
                    shots=shots,final_star=before['stars'][0],final_best=before['best'][0],
                    recorded_steps=self.replay_value('steps'),speed_controls=[1,0.5,0.25],
                    replay_score=live_score,post_result_display_score=display_score,
                    ignored_gameplay_controls=True,
                    entry_flush_matches_preexisting_earned_counters=True,
                    complete_stats_unchanged=True,
                    completed_and_early_exit_preserve_progress=True)

    def finish(self,result):
        self.emu.destroy()
        (self.out/'inputs.json').write_text(json.dumps(self.inputs,indent=2)+'\n')
        (self.out/'render-polls.json').write_text(json.dumps(self.polls,indent=2)+'\n')
        if result.get('status')=='passed':
            assert self.battery.exists(), 'The game did not persist a battery'
        if self.battery.exists():
            data=self.battery.read_bytes(); decoded=decode_save(data)
            shutil.copyfile(self.battery,self.out/'battery.dsv')
            result['battery']=dict(path=str(self.out/'battery.dsv'),bytes=len(data),sha256=digest(data),
                                   payload_bytes=decoded['size'],records=decoded['records'])
            if self.args.mode=='reload':
                assert data[:8192]==self.source_battery[:8192], 'Reload changed the earned EEPROM'
                result['unchanged_eeprom']=True
            if self.args.mode=='replay' and hasattr(self,'replay_battery'):
                assert data[:8192]==self.replay_battery[:8192], 'Replay changed earned EEPROM'
                result['unchanged_eeprom']=True
            if self.args.mode=='migrate':
                old=decode_save(self.source_battery)
                assert decoded['records']==1614
                assert decoded['stars'][:1590]==old['stars'] and decoded['best'][:1590]==old['best']
                assert decoded['stars'][1590:]==[0]*24 and decoded['best'][1590:]==[0]*24
                assert decoded['counters']==old['counters'] and decoded['options']==old['options']
                assert decoded['achievement_bits']==old['achievement_bits'] and decoded['outfit']==old['outfit']
                result['old_progress_preserved']=True
        result['rom_sha256']=digest(self.args.rom.read_bytes())
        result['symbols_sha256']=digest(self.args.symbols.read_bytes())
        result['ram_writes']=0
        if len(self.polls)>1:
            first,last=self.polls[0],self.polls[-1]
            elapsed=last['refresh']-first['refresh']
            result['performance']=dict(refresh_hz=DS_HZ,observed_refreshes=elapsed,
                completed_renders=last['frame']-first['frame'],
                rendered_fps=(last['frame']-first['frame'])*DS_HZ/elapsed,
                simulated_ticks=(last['time']-first['time'])/68,
                max_render_gap_ms=max(p['gap_refreshes'] or 0 for p in self.polls)*1000/DS_HZ,
                solver_cells_processed=last['cells']-first['cells'],
                scope='Actual DS ROM, public-input final civic contract with collapse enabled; DeSmuME refresh timing, not physical hardware')
        (self.out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
        print('ORIGINAL_DS_PROGRESS',json.dumps(result),flush=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--rom',type=Path,required=True)
    p.add_argument('--symbols',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--mode',choices=['earn','reload','migrate','replay'],default='earn')
    p.add_argument('--battery',type=Path)
    p.add_argument('--replay-touch',action='store_true',
                   help='Use the actual Replay/Speed/Again/Exit stylus buttons in replay mode')
    a=p.parse_args()
    if (a.mode in ('earn','replay'))==bool(a.battery):p.error('Only reload/migrate require --battery')
    if a.replay_touch and a.mode!='replay':p.error('--replay-touch requires --mode replay')
    session=Session(a)
    result={}
    try:
        result=getattr(session,a.mode)()
    except BaseException as e:
        result=dict(status='failed',error=str(e),final_state=session.state())
        raise
    finally:
        try:
            session.finish(result)
        except BaseException as e:
            result['status']='failed';result['verification_error']=str(e)
            (session.out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
            raise


if __name__=='__main__':main()

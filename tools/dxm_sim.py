"""Runs dxm's ARM driver (dxm/player.bin) in the unicorn emulator and mixes
the AICA voices it programs into a WAV file, to hear on a PC what the
Dreamcast should play (no interpolation, no envelopes generator, approximate
AICA volume and pan laws).

  arm-none-eabi-nm -n dxm/player.elf > nm.txt     (needs `counter`, `FIQ_div`)
  python -I tools/dxm_sim.py dxm/player.bin nm.txt assets/happy.dxm out.wav 60

Needs numpy and unicorn (pip install unicorn numpy).
"""
import sys, struct, math, wave
import numpy as np
from unicorn import *
from unicorn.arm_const import *

pbin, nmfile, mod, out, secs = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], float(sys.argv[5])
syms = {}
for l in open(nmfile):
    p = l.split()
    if len(p) == 3: syms[p[2]] = int(p[0], 16)

uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
uc.mem_map(0, 0x200000)
uc.mem_map(0x800000, 0x20000)
uc.mem_write(0, open(pbin, 'rb').read())
uc.mem_write(0x10000, open(mod, 'rb').read())
ram = None

class V:  # voice
    def __init__(s): s.r = [0]*32; s.on = False; s.pos = 0.0
voices = [V() for _ in range(64)]
now = 0.0
events = []

def on_write(uc_, access, addr, size, value, ud):
    off = addr - 0x800000
    if off >= 0x2000: return
    ch, reg = off // 0x80, (off % 0x80) // 4
    v = voices[ch]
    v.r[reg] = value & 0xffff
    if reg == 0 and (value & 0x8000):  # KYONEX
        events.append((now, ch, bool(value & 0x4000), list(v.r)))
uc.hook_add(UC_HOOK_MEM_WRITE, on_write, begin=0x800000, end=0x801fff)

def bad(uc_, access, addr, size, value, ud):
    print('UNMAPPED', [hex(uc_.reg_read(r)) for r in (UC_ARM_REG_R1,UC_ARM_REG_R6,UC_ARM_REG_R8,UC_ARM_REG_R9)], 'order/pat/row/rowofs/speed', struct.unpack('<5I',uc_.mem_read(0xb014,20)), hex(addr), 'pc', hex(uc_.reg_read(UC_ARM_REG_PC)), 'lr', hex(uc_.reg_read(UC_ARM_REG_LR))); return False
uc.hook_add(UC_HOOK_MEM_UNMAPPED, bad)
uc.reg_write(UC_ARM_REG_CPSR, 0xd3)
pc = 0
# init: run until done flag
for _ in range(200):
    uc.emu_start(pc, 0x1000000, count=200000); pc = uc.reg_read(UC_ARM_REG_PC)
    if struct.unpack('<I', uc.mem_read(0xb00c, 4))[0]: break
else:
    sys.exit('init not done')
uc.mem_write(0xb000, struct.pack('<I', 1)); uc.mem_write(0xb004, struct.pack('<I', 1))
cnt_addr = syms['counter']; div_addr = syms['FIQ_div']
counter = struct.unpack('<I', uc.mem_read(cnt_addr, 4))[0]
regs_snap = []
while now < secs:
    div = struct.unpack('<i', uc.mem_read(div_addr, 4))[0]
    counter += div; now = counter / 4410.0 - 0
    uc.mem_write(cnt_addr, struct.pack('<I', counter & 0xffffffff))
    uc.emu_start(pc, 0x1000000, count=300000); pc = uc.reg_read(UC_ARM_REG_PC)
    # snapshot of all voice regs at this tick (pitch/vol changes w/o key-on)
    regs_snap.append((now, [list(v.r) for v in voices]))
print('ticks', len(regs_snap), 'keyons', sum(1 for e in events if e[2]))

sram = bytes(uc.mem_read(0, 0x200000))
SR = 44100
N = int(secs * SR)
L = np.zeros(N); R = np.zeros(N)
state = [dict(on=False, pos=0.0, sa=0, fmt=0, loop=0, lsa=0, lea=0) for _ in range(64)]
ei = 0
snap_i = 0
times = [t for t, _ in regs_snap]
def decode_step(p):
    oct_ = (p >> 11) & 15
    if oct_ >= 8: oct_ -= 16
    return (2.0 ** oct_) * (1024 + (p & 1023)) / 1024.0
def gains(r):
    tl = (r[10] >> 8) & 0xff
    disdl = (r[9] >> 8) & 15
    dipan = r[9] & 31
    if disdl == 0: return 0.0, 0.0
    g = 10 ** (-(tl * 0.375) / 20) * 10 ** (-(3 * (15 - disdl)) / 20)
    att = 10 ** (-(3 * (dipan & 15)) / 20)
    if dipan & 16: return g * att, g     # attenuate left
    return g, g * att
for k in range(len(times)):
    t0 = times[k]; t1 = times[k + 1] if k + 1 < len(times) else secs
    # apply key events up to t0
    while ei < len(events) and events[ei][0] <= t0:
        _, ch, keyon, r = events[ei]; ei += 1
        s = state[ch]
        if keyon:
            cfg = r[0]
            s.update(on=True, pos=0.0, sa=((cfg & 0x1f) << 16) | r[1], fmt=(cfg >> 7) & 3, loop=(cfg >> 9) & 1, lsa=r[2], lea=r[3])
        else:
            s['on'] = False
    a, b = int(t0 * SR), min(N, int(t1 * SR))
    if a >= b: continue
    regs = regs_snap[k][1]
    for ch in range(64):
        s = state[ch]
        if not s['on']: continue
        r = regs[ch]
        step = decode_step(r[6]); gl, gr = gains(r)
        n = b - a
        pos = s['pos'] + step * np.arange(n)
        lsa, lea = s['lsa'], s['lea']
        if s['loop'] and lea > lsa:
            over = pos >= lea
            pos = np.where(over, lsa + np.mod(pos - lsa, lea - lsa), pos)
            endpos = s['pos'] + step * n
            s['pos'] = endpos if endpos < lea else lsa + (endpos - lsa) % (lea - lsa)
        else:
            valid = pos < lea
            if not valid.any(): s['on'] = False; continue
            pos = pos[valid]; s['pos'] += step * n
            if s['pos'] >= lea: s['on'] = False
        idx = pos.astype(np.int64)
        if s['fmt'] == 1:
            addr = s['sa'] + idx
            smp = np.frombuffer(sram, dtype=np.int8)[np.clip(addr, 0, 0x1fffff)] / 128.0
        elif s['fmt'] == 0:
            addr = (s['sa'] >> 1) + idx
            smp = np.frombuffer(sram, dtype='<i2')[np.clip(addr, 0, 0xfffff)] / 32768.0
        else:
            continue
        m = len(smp)
        L[a:a + m] += smp * gl; R[a:a + m] += smp * gr
peak = max(np.abs(L).max(), np.abs(R).max(), 1e-9)
print('peak', peak)
st = np.stack([L, R], 1) / peak * 0.9
w = wave.open(out, 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
w.writeframes((st * 32767).astype('<i2').tobytes()); w.close()

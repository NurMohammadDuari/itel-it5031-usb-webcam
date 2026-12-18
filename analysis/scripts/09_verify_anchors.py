#!/usr/bin/env python3
"""09_verify_anchors.py -- read-only re-verification of every binary anchor
cited by the IT5031 webcam reference code package.

Re-derives each anchor from the decompressed regions (kern.bin at 0x04000000,
init region at 0x042C9D10, ps.bin XIP at 0x0) rather than trusting prior
notes. Writes work/findings/09_verify_anchors.json. No file is modified.
"""
import json, struct, hashlib, os

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(BASE, 'work', 'decompressed')
OUT = os.path.join(BASE, 'work', 'findings', '09_verify_anchors.json')

kern = open(os.path.join(D, 'kern.bin'), 'rb').read()
init1 = open(os.path.join(D, 'init_042c9d10.mine.bin'), 'rb').read()
ps = open(os.path.join(BASE, 'work', 'evidence', 'it5031-first4m.bin'), 'rb').read()[0:0x100000]
user = open(os.path.join(D, 'user.bin'), 'rb').read()

KERN_BASE = 0x04000000
INIT_BASE = 0x042C9D10
out = {'mode': 'read-only', 'hashes': {}}

def sha(b):
    return hashlib.sha256(b).hexdigest()[:16]

out['hashes'] = {'kern.bin': sha(kern), 'init_042c9d10.mine.bin': sha(init1),
                 'ps(first1MiB)': sha(ps), 'user.bin': sha(user)}

# --- A1: kernel service message table at kern 0xF320 -----------------------
off = 0xF320
words = struct.unpack_from('<10I', kern, off)
out['A1_kern_msg_table_0xF320'] = {
    'word0_ptr': hex(words[0]),
    'msg_ids': [hex(w) for w in words[1:]],
    'word0_in_init_region': INIT_BASE <= words[0] < INIT_BASE + len(init1),
    'expect_ptr_0x042CF1BC': hex(words[0]) == '0x42cf1bc',
}

# --- A2: endpoint-name pointer table at init1 0x042CC71C --------------------
va = 0x042CC71C
fo = va - INIT_BASE
words = struct.unpack_from('<12I', init1, fo)
ptrs = [w for w in words if 0x04000000 <= w < KERN_BASE + len(kern)]
ep_strings = []
for p in ptrs:
    koff = p - KERN_BASE
    s = kern[koff:koff + 8].split(b'\x00')[0]
    ep_strings.append(s.decode('ascii', 'replace'))
out['A2_ep_name_table_0x042CC71C'] = {
    'file_offset': hex(fo),
    'pointers': [hex(w) for w in ptrs],
    'strings': ep_strings,
    'is_ep0_ep9': ep_strings[:4] == ['ep0', 'ep1', 'ep2', 'ep3'],
}

# --- A3: service state block init1 0x042CF1BC -------------------------------
fo = 0x042CF1BC - INIT_BASE
words = struct.unpack_from('<16I', init1, fo)
out['A3_service_state_0x042CF1BC'] = {
    'file_offset': hex(fo),
    'first16_words': [hex(w) for w in words],
}

# --- A4: runtime config slots 0x042D1740..0x042D1828 ------------------------
fo = 0x042D1740 - INIT_BASE
words = struct.unpack_from('<60I', init1, fo)
out['A4_config_slots_0x042D1740'] = {
    'file_offset': hex(fo),
    'words': [hex(w) for w in words],
    'nonzero_words': sum(1 for w in words if w),
}

# --- A5: mode flags init1 0x042D4930 ----------------------------------------
fo = 0x042D4930 - INIT_BASE
words = struct.unpack_from('<8I', init1, fo)
out['A5_mode_flags_0x042D4930'] = {'file_offset': hex(fo),
                                   'words': [hex(w) for w in words]}

# --- A6: IMG mutex pool literal 0x042CCFB8 ----------------------------------
# The pool itself lives at VA 0x042CCFB8 == init1 file offset 0x32A8;
# user.bin 0x8B9C holds the literal address (frame-mutex accessor literal pool).
needle = struct.pack('<I', 0x042CCFB8)
pool = struct.unpack_from('<8I', init1, 0x042CCFB8 - INIT_BASE)
out['A6_img_mutex_pool_0x042CCFB8'] = {
    'user_bin_literal_offset': hex(user.find(needle)),
    'init1_pool_file_offset': hex(0x042CCFB8 - INIT_BASE),
    'init1_pool_words': [hex(w) for w in pool],
    'user_literal_expect': '0x8b9c',
}

# --- A7: descriptor provider switch kern 0x04015FE4 (ARM mode) --------------
fo = 0x15FE4
insn = struct.unpack_from('<I', kern, fo)[0]
cond = insn >> 28
out['A7_provider_0x04015FE4'] = {
    'file_offset': hex(fo),
    'first_insn': hex(insn),
    'looks_like_arm_prologue': (insn & 0x0FFF0000) in (0x092D0000,) or (insn & 0x0F000000) == 0x09000000,
    'cond_field': hex(cond),
    'next8': [hex(struct.unpack_from('<I', kern, fo + 4 * i)[0]) for i in range(1, 9)],
}

# --- A8: mode probes kern 0x0400EB48 / 68 / 74 -------------------------------
probes = {}
for name, va in [('0x400EB48', 0xEB48), ('0x400EB68', 0xEB68), ('0x400EB74', 0xEB74)]:
    words = struct.unpack_from('<8I', kern, va)
    probes[name] = {'file_offset': hex(va),
                    'insns': [hex(w) for w in words]}
out['A8_mode_probes'] = probes

# --- A9: ps.bin device descriptors with SPRD VID 0x1782 ---------------------
# idVendor sits at offset 8 of an 18-byte device descriptor.
devs = []
i = 0
while True:
    i = ps.find(b'\x82\x17', i)
    if i < 0 or i < 8:
        break
    d0 = i - 8
    if ps[d0] == 18 and ps[d0 + 1] == 0x01:
        d = ps[d0:d0 + 18]
        devs.append({'off': hex(d0), 'pid': hex(struct.unpack_from('<H', d, 10)[0]),
                     'class': hex(d[12]), 'n_configs': d[15],
                     'raw': d.hex()})
    i += 2
out['A9_ps_device_descriptors'] = devs

# --- A10: ps.bin configuration descriptors ----------------------------------
cfgs = []
i = 0
while True:
    i = ps.find(b'\x09\x02', i)
    if i < 0:
        break
    if i + 2 <= len(ps):
        total = struct.unpack_from('<H', ps, i + 2)[0]
        if 25 <= total <= 255 and i + total <= len(ps):
            cfgs.append({'off': hex(i), 'wTotalLength': total})
    i += 2
out['A10_ps_config_descriptors'] = cfgs

# --- A11: user.bin capture-callback semaphore string ------------------------
out['A11_user_camera_strings'] = {
    'capture_callback_semaphore': hex(user.find(b'capture callback semaphore')),
    'MJPG_ENC_queue': hex(user.find(b'MJPG_ENC queue')),
    'img_get_frame_mutex': hex(user.find(b'IMG_GET_FRAME_MUTEX')),
    'expect_capture': '0x21a5ec', 'expect_mjpg_enc': '0x119850',
}

ok = (out['A1_kern_msg_table_0xF320']['expect_ptr_0x042CF1BC']
      and out['A2_ep_name_table_0x042CC71C']['is_ep0_ep9']
      and out['A6_img_mutex_pool_0x042CCFB8']['user_bin_literal_offset'] == '0x8b9c')
out['all_core_anchors_verified'] = ok
os.makedirs(os.path.dirname(OUT), exist_ok=True)
json.dump(out, open(OUT, 'w'), indent=1)
print('all_core_anchors_verified =', ok)
for k in ('A1_kern_msg_table_0xF320', 'A2_ep_name_table_0x042CC71C',
          'A6_img_mutex_pool_0x042CCFB8', 'A9_ps_device_descriptors',
          'A10_ps_config_descriptors', 'A11_user_camera_strings'):
    print(k, json.dumps(out[k]))

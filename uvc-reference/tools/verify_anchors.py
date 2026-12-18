#!/usr/bin/env python3
"""verify_anchors.py -- read-only re-verification of every binary anchor
cited by the IT5031 webcam reference code package (INTEGRATION.md table).

Usage:
    python3 verify_anchors.py [workspace_dir]

workspace_dir must contain:
    work/decompressed/{kern.bin,user.bin,rsrc.bin,init_042c9d10.mine.bin}
    work/evidence/it5031-first4m.bin          (first 1 MiB read for ps.bin)

Default workspace = parent of this file's grandparent (the analysis
bundle layout). Writes verify_anchors.json next to itself. Read-only.
"""
import json, struct, hashlib, os, sys

BASE = sys.argv[1] if len(sys.argv) > 1 else None
if not BASE:
    # walk upward from this script looking for work/decompressed/kern.bin
    probe = os.path.dirname(os.path.abspath(__file__))
    for _ in range(6):
        if os.path.isfile(os.path.join(probe, 'work', 'decompressed',
                                       'kern.bin')):
            BASE = probe
            break
        probe = os.path.dirname(probe)
    if not BASE:
        BASE = os.getcwd()
D = os.path.join(BASE, 'work', 'decompressed')
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                   'verify_anchors.json')

kern = open(os.path.join(D, 'kern.bin'), 'rb').read()
init1 = open(os.path.join(D, 'init_042c9d10.mine.bin'), 'rb').read()
ps = open(os.path.join(BASE, 'work', 'evidence', 'it5031-first4m.bin'),
          'rb').read()[0:0x100000]
user = open(os.path.join(D, 'user.bin'), 'rb').read()

KERN_BASE = 0x04000000
INIT_BASE = 0x042C9D10
out = {'mode': 'read-only', 'hashes': {}}

def sha(b):
    return hashlib.sha256(b).hexdigest()[:16]

out['hashes'] = {'kern.bin': sha(kern), 'init_042c9d10.mine.bin': sha(init1),
                 'ps(first1MiB)': sha(ps), 'user.bin': sha(user)}

# --- A1: kernel service message table at kern 0xF320 -----------------------
words = struct.unpack_from('<10I', kern, 0xF320)
out['A1_kern_msg_table_0xF320'] = {
    'word0_ptr': hex(words[0]),
    'msg_ids': [hex(w) for w in words[1:]],
    'expect_ptr_0x042CF1BC': hex(words[0]) == '0x42cf1bc',
}

# --- A2: endpoint-name pointer table at init1 0x042CC71C --------------------
words = struct.unpack_from('<12I', init1, 0x042CC71C - INIT_BASE)
ptrs = [w for w in words if 0x04000000 <= w < KERN_BASE + len(kern)]
ep_strings = [kern[p - KERN_BASE:p - KERN_BASE + 8].split(b'\x00')[0].decode(
    'ascii', 'replace') for p in ptrs]
out['A2_ep_name_table_0x042CC71C'] = {
    'pointers': [hex(w) for w in ptrs], 'strings': ep_strings,
    'is_ep0_ep9': ep_strings[:4] == ['ep0', 'ep1', 'ep2', 'ep3'],
}

# --- A3/A4/A5: service state, config slots, mode flags ----------------------
out['A3_service_state_0x042CF1BC'] = {
    'first16_words': [hex(w) for w in
                      struct.unpack_from('<16I', init1, 0x042CF1BC - INIT_BASE)]}
slot_words = struct.unpack_from('<60I', init1, 0x042D1740 - INIT_BASE)
out['A4_config_slots_0x042D1740'] = {
    'template_ptrs_at_word8_9': [hex(slot_words[8]), hex(slot_words[9])],
    'expect': ['0x4042e40', '0x4042eb0'],
    'nonzero_words': sum(1 for w in slot_words if w)}
out['A5_mode_flags_0x042D4930'] = {
    'words': [hex(w) for w in struct.unpack_from('<8I', init1,
                                                 0x042D4930 - INIT_BASE)]}

# --- A6: IMG mutex pool ------------------------------------------------------
needle = struct.pack('<I', 0x042CCFB8)
out['A6_img_mutex_pool_0x042CCFB8'] = {
    'user_bin_literal_offset': hex(user.find(needle)),
    'init1_pool_file_offset': hex(0x042CCFB8 - INIT_BASE),
    'user_literal_expect': '0x8b9c'}

# --- A7: descriptor provider switch kern 0x04015FE4 (ARM) --------------------
insn = struct.unpack_from('<I', kern, 0x15FE4)[0]
out['A7_provider_0x04015FE4'] = {
    'first_insn': hex(insn),
    'is_arm_push_prologue': (insn & 0x0FFF0000) == 0x092D0000}

# --- A8: mode probes ----------------------------------------------------------
probes = {}
for name, va in [('0x400EB48', 0xEB48), ('0x400EB68', 0xEB68),
                 ('0x400EB74', 0xEB74)]:
    probes[name] = [hex(w) for w in struct.unpack_from('<8I', kern, va)]
out['A8_mode_probes'] = probes

# --- A9/A10: ps.bin device + config descriptors ------------------------------
devs = []
i = 0
while True:
    i = ps.find(b'\x82\x17', i)
    if i < 0 or i < 8:
        break
    d0 = i - 8
    if ps[d0] == 18 and ps[d0 + 1] == 0x01:
        d = ps[d0:d0 + 18]
        devs.append({'off': hex(d0),
                     'pid': hex(struct.unpack_from('<H', d, 10)[0]),
                     'raw': d.hex()})
    i += 2
out['A9_ps_device_descriptors'] = devs
cfgs = []
i = 0
while True:
    i = ps.find(b'\x09\x02', i)
    if i < 0:
        break
    total = struct.unpack_from('<H', ps, i + 2)[0]
    if 25 <= total <= 255 and i + total <= len(ps):
        cfgs.append({'off': hex(i), 'wTotalLength': total})
    i += 2
out['A10_ps_config_descriptors'] = cfgs

# --- A11: user.bin camera strings --------------------------------------------
out['A11_user_camera_strings'] = {
    'capture_callback_semaphore': hex(user.find(b'capture callback semaphore')),
    'MJPG_ENC_queue': hex(user.find(b'MJPG_ENC queue')),
    'img_get_frame_mutex': hex(user.find(b'IMG_GET_FRAME_MUTEX')),
    'expect': ['0x21a5ec', '0x119850', '0x8ba0']}

# --- A12: controller base refs in init region --------------------------------
needle = struct.pack('<I', 0x20A00000)
refs = []
i = 0
while True:
    i = init1.find(needle, i)
    if i < 0:
        break
    refs.append(hex(i + INIT_BASE))
    i += 1
out['A12_controller_base_0x20A00000'] = {'init_region_VA_refs': refs}

ok = (out['A1_kern_msg_table_0xF320']['expect_ptr_0x042CF1BC']
      and out['A2_ep_name_table_0x042CC71C']['is_ep0_ep9']
      and out['A4_config_slots_0x042D1740']['template_ptrs_at_word8_9']
          == ['0x4042e40', '0x4042eb0']
      and out['A6_img_mutex_pool_0x042CCFB8']['user_bin_literal_offset']
          == '0x8b9c'
      and out['A11_user_camera_strings']['capture_callback_semaphore']
          == '0x21a5ec')
out['all_core_anchors_verified'] = ok
json.dump(out, open(OUT, 'w'), indent=1)
print('all_core_anchors_verified =', ok)
print('report written to', OUT)

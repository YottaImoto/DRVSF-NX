#!/usr/bin/env python3
"""drvsf-nx: Remaps Renut's D3DDevice offsets, guest data globals, and D3D9 hook table
from renut_ultimate_base (Katamari, XDK 2.0.5632) to Driver: San Francisco
(Title ID 5553087E, Media ID 24746DEA, XDK 2.0.20500.0 D3D9LTCG).

Verified CDevice layout deltas (Katamari 2.0.5632 -> Driver SF 2.0.20500):
  0x0000..0x2A87: +0      (m_Pending, m_pRing, m_Constants @ 0x480, packets @ 0x2880..0x2A80)
  0x2A88..0x2DF3: +0x80   (ThreadId 0x2B08, FenceCompletion 0x2B10, FenceTag 0x2B1C, Flags 0x2B3C)
  0x2DF4..0x2F00: +0x134  (VertexDeclaration 0x2F58)
  0x2F80..0x3480: +0x100  (OwnDecl 0x3098, IB 0x318C, RTs 0x3190, DS 0x31A0, Streams 0x31A4,
                           Textures 0x31F8, Viewport 0x3260, Scissor 0x327C, PS 0x328C, VS 0x3290,
                           Predication 0x329C, Snapshot 0x32A0, TilingSurfaces 0x32B0,
                           TileCount 0x32C4, TileRects 0x32C8, TileOrigins 0x33B8, TilingExtent 0x3474)
  0x34B4..0x39F0: +0x12C  (CommandBuffer 0x35E0, AutoDepthStencil 0x3AFC, AutoFront 0x3B00, AutoBack 0x3B04)
  0x3A20..0x3A70: +0x110  (FenceRingBits 0x3B40, PresentFenceTag 0x3B54)
  0x4080..0x5500: +0x130  (SwapCount 0x41C8, SideBuffer 0x4270, FenceNoWrite 0x5534)
  BehaviorFlags:  0x56F8 -> 0x5EC8 (24264)
  kDeviceAllocSize: 0x5700 -> 0x6000 (24576)
"""
import argparse
import os
import re
import struct
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GPU = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu')
HOOKS = os.path.join(GPU, 'd3d', 'hooks')
IMG_PATH = os.path.join(ROOT, 'out', 'renut_image.bin')
if not os.path.exists(IMG_PATH):
    IMG_PATH = os.path.join(os.path.dirname(ROOT), 'out', 'renut_image.bin')

# Katamari -> Driver SF guest data addresses
DATA_KAT_TO_DSF = {
    0x82AD93F8: 0x82B16640,  # kGlobalQwordVa (CreateDevice sub_822BB500)
    0x82000750: 0x82000A28,  # kVdGlobalDeviceImportSlot (XenonGpu_Init sub_822CAA68)
    # Full viewport uses the numeric SetViewport overload below.
    0x8315DFE0: 0x82B16730,  # kGameNoLargePagesVa (XPhysicalAlloc sub_822E2440/C8)
    0x820FA9D0: 0x8211B2A8,  # kFormatTable (FindTextureSize sub_822C1080)
    0x8315E830: 0x8327E62C,  # kHiZOwnerVa (CreateSurface sub_822C2C20 / Destroy sub_822BD6A8)
    0x82AD8E48: 0x82AD1758,  # kRenderStateTable (101 records, 91 unique)
    0x82AD9308: 0x82AD1C48,  # kSamplerStateTable (20 records, 20 unique)
}

def dsf_from_kat(kat_v):
    if kat_v == 0x5700:
        return 0x6000
    if kat_v == 22264 or kat_v == 0x56F8:
        return 24264
    if kat_v == 0x2A80:
        return 0x2B00
    if 0x2A88 <= kat_v <= 0x2DF3:
        return kat_v + 0x80
    # Driver SF splits the sampler arrays and aligns the declaration data.
    if 0x2E28 <= kat_v <= 0x2E74:
        return kat_v + 0x138
    fields = {0x2E8C: 0x2A70, 0x2EA6: 0x2FC4, 0x2EC0: 0x2FDE,
              0x2EDA: 0x2A8A, 0x2EF4: 0x2FF8}
    if kat_v in fields:
        return fields[kat_v]
    if 0x2DF4 <= kat_v <= 0x2F00:
        return kat_v + 0x134
    if 0x2F80 <= kat_v <= 0x3480:
        return kat_v + 0x100
    if 0x34A0 <= kat_v <= 0x3A10:
        return kat_v + 0x12C
    if 0x3A20 <= kat_v <= 0x3A70:
        return kat_v + 0x110
    if 0x4080 <= kat_v <= 0x5500:
        return kat_v + 0x130
    return kat_v

# Verified Driver SF hooks by (filename, hook_handler_name, occurrence_index)
# NOTE: LTCG functions with non-standard argument counts (CreateDevice, Swap, DrawIndexedVertices,
# CreateSurface, XGSetVertexDeclarationHeader, D3DVertexShader_Bind, SetSurfaces) are wired via
# custom raw/LTCG hooks separately so they don't misread dropped registers.
HOOK_MAP = {
    # device.cpp
    ('device.cpp', 'D3DDevice_AcquireThreadOwnership_hook', 0): 'sub_822BB0E8',
    ('device.cpp', 'D3DDevice_InsertCallback_hook', 0): 'sub_822C36E0',
    ('device.cpp', 'D3D_SynchronizeToPresentationInterval_hook', 0): 'sub_822C5750',
    ('device.cpp', 'D3DDevice_SetGammaRamp_flags_hook', 0): 'sub_822BAE80',
    ('device.cpp', 'D3DDevice_SetPWLGamma_flags_hook', 0): 'sub_822BAF50',
    ('device.cpp', 'D3D_XenonGpu_Initialize_hook', 0): 'sub_822CAA68',
    ('device.cpp', 'D3D_InitializeApiState_hook', 0): 'sub_822CA168',
    ('device.cpp', 'D3D_InitializePresentationParameters_hook', 0): 'sub_822CA440',
    ('device.cpp', 'D3D_CDevice_Uninitialize_hook', 0): 'sub_822BB670',
    ('device.cpp', 'KickOff_hook', 0): 'sub_822BCCB0',
    ('device.cpp', 'KickOffSegment_hook', 0): 'sub_822BBED8',
    ('device.cpp', 'BeginRingBig_hook', 0): 'sub_822BECB0',
    ('device.cpp', 'RingBufferDeviceAllocate_hook', 0): 'sub_822CD3B8',
    ('device.cpp', 'D3DDevice_SetRingBufferParameters_hook', 0): 'sub_822BD2A0',
    ('device.cpp', 'IsFencePending_hook', 0): 'sub_822BBB78',
    ('device.cpp', 'BlockOnFence_hook', 0): 'sub_822BCDB0',
    ('device.cpp', 'D3DResource_GetDevice_hook', 0): 'sub_822BDFC8',

    # draw.cpp
    ('draw.cpp', 'D3DDevice_ClearF_hook', 0): 'sub_822C7BE0',
    ('draw.cpp', 'D3DDevice_Resolve_hook', 0): 'sub_822C8328',
    ('draw.cpp', 'D3DDevice_SetVertexShader_hook', 0): 'sub_822B6990',
    ('draw.cpp', 'D3DDevice_SetPixelShader_hook', 0): 'sub_822B65B0',

    # resource.cpp
    ('resource.cpp', 'D3DDevice_CreateTexture_hook', 0): 'sub_822C2B00',
    ('resource.cpp', 'D3DResource_Destroy_hook', 0): 'sub_822BD6A8',
    ('resource.cpp', 'LockResource_hook', 0): 'sub_822BD9B8',
    ('resource.cpp', 'D3D_UnlockResource_hook', 0): 'sub_822BDCB8',
    ('resource.cpp', 'D3D_LockSurface_hook', 0): 'sub_822C20E0',
    ('resource.cpp', 'D3D_Lock2DSurface_hook', 0): 'sub_822C21A0',
    ('resource.cpp', 'D3D_Lock3DSurface_hook', 0): 'sub_822C2230',
    ('resource.cpp', 'D3DLineTexture_LockRect_hook', 0): 'sub_822C2AD0',
    ('resource.cpp', 'D3DSurface_LockRect_hook', 0): 'sub_822C2E10',
    ('resource.cpp', 'D3DVolume_LockBox_hook', 0): 'sub_822C2E90',
    ('resource.cpp', 'D3DArrayTexture_UnlockRect_hook', 0): 'sub_822C2AE8',
    ('resource.cpp', 'D3DSurface_UnlockRect_hook', 0): 'sub_822C2E30',
    ('resource.cpp', 'D3DResource_AddRef_hook', 0): 'sub_822BDED0',
    ('resource.cpp', 'D3DResource_Release_hook', 0): 'sub_822BDF48',
    ('resource.cpp', 'D3DSurface_GetDesc_hook', 0): 'sub_822C2D78',
    ('resource.cpp', 'D3DVolume_GetDesc_hook', 0): 'sub_822C2E48',
    ('resource.cpp', 'Get2DSurfaceDesc', 0): 'sub_822C1A60',
    ('resource.cpp', 'Get2DSurfaceDesc', 1): 'sub_822C2920',
    ('resource.cpp', 'Get3DSurfaceDesc', 0): 'sub_822C1B60',
    ('resource.cpp', 'Get3DSurfaceDesc', 1): 'sub_822C29F8',
    ('resource.cpp', 'LevelLayout_hook', 0): 'sub_822C1690',
    ('resource.cpp', 'SubresourceLayout_hook', 0): 'sub_822C1C60',
    ('resource.cpp', 'D3DBaseTexture_GetLevelCount_hook', 0): 'sub_822C2840',
    ('resource.cpp', 'D3DTexture_GetSurfaceLevel_hook', 0): 'sub_822C2850',
    ('resource.cpp', 'D3DCubeTexture_GetCubeMapSurface_hook', 0): 'sub_822C2928',
    ('resource.cpp', 'D3DVolumeTexture_GetVolumeLevel_hook', 0): 'sub_822C2A00',
    ('resource.cpp', 'SetTextureHeader_hook', 0): 'sub_822C22D8',
    ('resource.cpp', 'FindTextureSize_hook', 0): 'sub_822C1080',
    ('resource.cpp', 'GetMaxMipLevels_hook', 0): 'sub_822C0ED8',
    ('resource.cpp', 'GetTextureDimensions_hook', 0): 'sub_822C1400',
    ('resource.cpp', 'GetGpuTextureDimensions_hook', 0): 'sub_822C1498',
    ('resource.cpp', 'BlockSizeOfGpuFormat_hook', 0): 'sub_822C0E40',
    ('resource.cpp', 'AlignTextureDimensions_hook', 0): 'sub_822C0F60',
    ('resource.cpp', 'GetMipTailLevelOffsetCoords_hook', 0): 'sub_822C1538',

    # shader.cpp
    ('shader.cpp', 'D3DDevice_CreateVertexShader_hook', 0): 'sub_822B68A0',
    ('shader.cpp', 'D3DDevice_CreatePixelShader_hook', 0): 'sub_822B64C0',
    ('shader.cpp', 'XGRegisterVertexShader_hook', 0): 'sub_822B67A8',
    ('shader.cpp', 'XGRegisterPixelShader_hook', 0): 'sub_822B6488',

    # state.cpp
    ('state.cpp', 'D3DDevice_SetTexture_hook', 0): 'sub_822C2EB0',
    ('state.cpp', 'D3DDevice_SetStreamSource_hook', 0): 'sub_822BA020',
    ('state.cpp', 'D3DDevice_SetIndices_hook', 0): 'sub_822BA140',
    ('state.cpp', 'D3DDevice_SetViewport_hook', 0): 'sub_822B9FA0',
    ('state.cpp', 'D3D_SetViewport_hook', 0): 'sub_822B7938',
    ('state.cpp', 'D3DDevice_SetScissorRect_hook', 0): 'sub_822B9EA8',
    ('state.cpp', 'D3D_SetSurfaceClip_hook', 0): 'sub_822B7648',
    ('state.cpp', 'D3DDevice_SetRenderTarget_hook', 0): 'sub_822BA1D0',
    ('state.cpp', 'D3DDevice_SetDepthStencilSurface_hook', 0): 'sub_822BA560',
    ('state.cpp', 'D3D_SetSurfaceInfo_hook', 0): 'sub_822B75B8',
    ('state.cpp', 'D3DDevice_SetPredication_hook', 0): 'sub_822B74C0',
    ('state.cpp', 'D3DDevice_UnsetAll_hook', 0): 'sub_822BB768',
    ('state.cpp', 'D3DDevice_BlockUntilIdle_hook', 0): 'sub_822BD190',
    ('state.cpp', 'D3DDevice_SetVertexShaderConstantB_hook', 0): 'sub_822B6318',
    ('state.cpp', 'D3DDevice_SetPixelShaderConstantB_hook', 0): 'sub_822B6378',
    ('state.cpp', 'D3DDevice_SetVertexShaderConstantI_hook', 0): 'sub_822B63D8',
    ('state.cpp', 'D3DDevice_SetPixelShaderConstantI_hook', 0): 'sub_822B6430',
}

RAW_MAP = {
    ('draw.cpp', 'sub_824EFBC8'): 'sub_822C6530',  # D3DDevice_BeginTiling
    ('draw.cpp', 'sub_824F0150'): 'sub_822C6768',  # D3DDevice_EndTiling
}

def load_state_tables():
    with open(IMG_PATH, 'rb') as f:
        img = f.read()
    def u32(va):
        off = va - 0x82000000
        return struct.unpack('>I', img[off:off+4])[0]
    rs_g = [u32(0x82AD1758 + i*12) for i in range(101)]
    rs_s = [u32(0x82AD1758 + i*12 + 4) for i in range(101)]
    cg, cs = Counter(rs_g), Counter(rs_s)
    rs = {}
    for i in range(101):
        if cg[rs_g[i]] == 1:
            rs[('GetRenderStateHook', i)] = f'sub_{rs_g[i]:08X}'
        if cs[rs_s[i]] == 1:
            rs[('SetRenderStateHook', i)] = f'sub_{rs_s[i]:08X}'
    ss = {}
    for i in range(20):
        g, s = u32(0x82AD1C48 + i*12), u32(0x82AD1C48 + i*12 + 4)
        ss[('GetSamplerStateHook', i)] = f'sub_{g:08X}'
        ss[('SetSamplerStateHook', i)] = f'sub_{s:08X}'
    return rs, ss

def remap_offsets(dry_run=False):
    pair_re = re.compile(r'(0x[0-9A-Fa-f]+|\d+)->(0x[0-9A-Fa-f]+|\d+)')
    total_lines = 0
    for dirpath, _, files in os.walk(GPU):
        for fn in sorted(files):
            if not fn.endswith(('.h', '.cpp')):
                continue
            path = os.path.join(dirpath, fn)
            raw = open(path, encoding='utf-8', newline='').read()
            nl = '\r\n' if '\r\n' in raw else '\n'
            lines = raw.split(nl)
            changed = False
            for i, line in enumerate(lines):
                if 'drvsf-nx:' in line:
                    continue
                cut = line.find('//')
                head, tail = (line, '') if cut < 0 else (line[:cut], line[cut:])
                new_head = head
                edits = []

                if fn == 'draw.cpp' and 'kFullViewport' in head:
                    if 'constexpr u32 kFullViewport' in head:
                        lines[i] = '// Driver SF uses the full surface extent directly.'
                    else:
                        lines[i] = line.replace('native::SetViewport(d, kFullViewport)',
                                                'native::SetViewport(d, 0.f, 0.f, 65535.f, 65535.f, 0.f, 1.f)')
                    changed |= lines[i] != line
                    continue
                # 1. Guest data addresses (Katamari -> Driver SF)
                for kat_va, dsf_va in DATA_KAT_TO_DSF.items():
                    for s in (f'0x{kat_va:08X}', f'0x{kat_va:08x}'):
                        if s in new_head:
                            new_head = new_head.replace(s, f'0x{dsf_va:08X}')
                            edits.append(f'{s}->0x{dsf_va:08X}')

                # 2. Offset literals previously rewritten by katamari-nx (comment has 'OLD->NEW')
                if 'katamari-nx:' in tail and '->' in tail:
                    kat_part = tail[tail.index('katamari-nx:'):]
                    for old_s, kat_s in pair_re.findall(kat_part):
                        hexa = kat_s.lower().startswith('0x')
                        kat_v = int(kat_s, 16) if hexa else int(kat_s)
                        if kat_v >= 0x82000000:
                            continue
                        dsf_v = dsf_from_kat(kat_v)
                        if dsf_v == kat_v:
                            continue
                        dsf_s = f'0x{dsf_v:X}' if hexa else str(dsf_v)
                        pat = re.compile(r'(?<![0-9A-Za-z_.])' + re.escape(kat_s) + r'(?![0-9A-Za-z_.])', re.I)
                        if pat.search(new_head):
                            new_head = pat.sub(dsf_s, new_head)
                            edits.append(f'{kat_s}->{dsf_s}')

                if new_head != head:
                    lines[i] = new_head + tail + f'  // drvsf-nx: {", ".join(edits)}'
                    changed = True
                    total_lines += 1
            if changed and not dry_run:
                open(path, 'w', encoding='utf-8', newline='').write(nl.join(lines))
    print(f'[offsets] Rewrote {total_lines} lines across app/src/renut_engine/gpu/')

def remap_hooks(dry_run=False):
    rs_map, ss_map = load_state_tables()
    hook_re = re.compile(
        r'^(\s*)BANJO_RENUT_(UNHOOKED_)?(HOOK|HOOK_SHARED|HOOK_RAW|HOOK_RAW_SHARED)\((sub_[0-9A-Fa-f]{8})(,\s*([^)]+))?\)(.*)$'
    )
    rs_ss_re = re.compile(r'^(Set|Get)(Render|Sampler)StateHook<(\d+)>$')
    used = {}
    stats = {'mapped': 0, 'rs_ss': 0, 'unhooked': 0}

    for fn in sorted(os.listdir(HOOKS)):
        if not fn.endswith('.cpp'):
            continue
        path = os.path.join(HOOKS, fn)
        raw = open(path, encoding='utf-8', newline='').read()
        nl = '\r\n' if '\r\n' in raw else '\n'
        lines = raw.split(nl)
        occ = {}
        changed = False
        for i, line in enumerate(lines):
            m = hook_re.match(line)
            if not m:
                continue
            indent, unhooked, kind, old_sub, comma_handler, handler, rest = m.groups()
            target = None
            reason = ''
            if kind in ('HOOK_RAW', 'HOOK_RAW_SHARED'):
                if (fn, old_sub) in RAW_MAP:
                    target = RAW_MAP[(fn, old_sub)]
                    reason = 'drvsf-nx raw hook'
                    stats['mapped'] += 1
                else:
                    stats['unhooked'] += 1
            else:
                h = handler.strip()
                rsm = rs_ss_re.match(h)
                if rsm:
                    gs, kind_rs, idx_s = rsm.groups()
                    idx = int(idx_s)
                    key = (f'{gs}{kind_rs}StateHook', idx)
                    target = (rs_map if kind_rs == 'Render' else ss_map).get(key)
                    if target:
                        reason = f'drvsf-nx {kind_rs}State[{idx}] {gs}'
                        stats['rs_ss'] += 1
                    else:
                        stats['unhooked'] += 1
                else:
                    idx = occ.get(h, 0)
                    occ[h] = idx + 1
                    target = HOOK_MAP.get((fn, h, idx))
                    if target:
                        reason = f'drvsf-nx {h}'
                        stats['mapped'] += 1
                    else:
                        stats['unhooked'] += 1

            clean_rest = re.sub(r'\s*//\s*katamari-nx:.*$', '', rest)
            base_kind = {'HOOK_SHARED': 'HOOK', 'HOOK_RAW_SHARED': 'HOOK_RAW'}.get(kind, kind)
            if target:
                if target in used:
                    raise RuntimeError(f'Duplicate hook target {target}: {used[target]} vs {(fn, handler)}')
                used[target] = (fn, handler or old_sub)
                if comma_handler:
                    new_line = f'{indent}BANJO_RENUT_{base_kind}({target}{comma_handler}){clean_rest}  // {reason}'
                else:
                    new_line = f'{indent}BANJO_RENUT_{base_kind}({target}){clean_rest}  // {reason}'
            else:
                if comma_handler:
                    new_line = f'{indent}BANJO_RENUT_UNHOOKED_{base_kind}({old_sub}{comma_handler}){clean_rest}  // drvsf-nx: unhooked'
                else:
                    new_line = f'{indent}BANJO_RENUT_UNHOOKED_{base_kind}({old_sub}){clean_rest}  // drvsf-nx: unhooked'
            if new_line != line:
                lines[i] = new_line
                changed = True
        if changed and not dry_run:
            open(path, 'w', encoding='utf-8', newline='').write(nl.join(lines))
    print(f'[hooks] {stats} (total active: {stats["mapped"] + stats["rs_ss"]})')

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    remap_offsets(dry_run=a.dry_run)
    remap_hooks(dry_run=a.dry_run)

if __name__ == '__main__':
    main()

// AMD FidelityFX Super Resolution 1 (EASU) scan-out pass for present.cpp.
//   - Upscaled / anamorphic frames (e.g. Driver SF 1088x720 -> 1280x720 handheld or -> 1920x1080 docked):
//     full 12-tap AMD FSR 1 EASU directional edge-adaptive reconstruction.
//   - Exact 1:1 frames: direct 1-load scan-out.
// Preserves full game gamma ramp & brightness in the same single scan-out pass.
//
// UtilityPush:
//   scale        (src_w / out_w, src_h / out_h)  CPU-precomputed EASU viewport ratio
//   translate    (1 / tex_w, 1 / tex_h)          CPU-precomputed inverse full source texture size
//   textureIndex front buffer descriptor
//   samplerIndex linear clamp sampler slot
//   param0       packed uint: (src_w & 0xFFFF) | ((src_h & 0xFFFF) << 16)
//   param1       gamma ramp slot bits (0 = none, 1 = identity, >1 = 1024x1 ramp texture slot)
#include "utility.hlsli"

#define A_GPU 1
#define A_HLSL 1
#define FSR_EASU_F 1
#include "ffx/ffx_a.h"
#include "ffx/ffx_fsr1.h"

AF4 FsrEasuRF(AF2 uv)
{
    return g_Textures[g_Push.textureIndex].GatherRed(g_Samplers[g_Push.samplerIndex], uv);
}

AF4 FsrEasuGF(AF2 uv)
{
    return g_Textures[g_Push.textureIndex].GatherGreen(g_Samplers[g_Push.samplerIndex], uv);
}

AF4 FsrEasuBF(AF2 uv)
{
    return g_Textures[g_Push.textureIndex].GatherBlue(g_Samplers[g_Push.samplerIndex], uv);
}

float4 main(float4 position : SV_Position) : SV_Target0
{
    AF3 color;
    if (g_Push.scale.x >= 1.0 && g_Push.scale.y >= 1.0)
    {
        color = g_Textures[g_Push.textureIndex].Load(int3(int2(position.xy), 0)).rgb;
    }
    else
    {
        // Full-viewport FsrEasuCon from CPU-precomputed ratios (zero per-pixel divisions).
        const float2 ratio = g_Push.scale;
        const float2 inv = g_Push.translate;
        const uint4 con0 = asuint(float4(ratio, 0.5 * ratio - 0.5));
        const uint4 con1 = asuint(float4(inv, inv.x, -inv.y));
        const uint4 con2 = asuint(float4(-inv.x, 2.0 * inv.y, inv.x, 2.0 * inv.y));
        const uint4 con3 = asuint(float4(0.0, 4.0 * inv.y, 0.0, 0.0));
        FsrEasuF(color, AU2(position.xy), con0, con1, con2, con3);
    }
    color = saturate(color);

    const uint ramp = asuint(g_Push.param1);
    if (ramp == 1u)
    {
        const uint3 v = uint3(round(color * 1023.0));
        color = float3((min(v, 1023u) * 510u + 1023u) / 2046u) / 255.0;
    }
    else if (ramp != 0u)
    {
        const int3 v = int3(round(color * 1023.0));
        color.r = g_Textures[NonUniformResourceIndex(ramp)].Load(int3(v.r, 0, 0)).r;
        color.g = g_Textures[NonUniformResourceIndex(ramp)].Load(int3(v.g, 0, 0)).g;
        color.b = g_Textures[NonUniformResourceIndex(ramp)].Load(int3(v.b, 0, 0)).b;
    }

    return float4(color, 1.0);
}

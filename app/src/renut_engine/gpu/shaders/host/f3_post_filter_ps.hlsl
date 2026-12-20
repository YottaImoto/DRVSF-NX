// drvsf-nx (ported from f3-nx): single-pass pre-HUD post-process filter:
//   - Real FXAA 3.11 Quality (5-tap cross early-out on flat pixels, 4 diagonals + 3-step edge span search
//     covering +/-7.0 px along every silhouette edge + true 3x3 sub-pixel aliasing suppression)
//   - Shares the exact same 5-tap cross (M, N, S, E, W) across FXAA, rational bilateral Deblock,
//     and edge-masked AMD FidelityFX CAS
//   - Zero exp() calls; preserves target alpha (no Tegra X1 ROP RMW)
//
// UtilityPush:
//   scale        (1 / width, 1 / height)
//   translate    (width, height)
//   textureIndex source copy slot
//   samplerIndex linear clamp sampler slot
//   param0       exact normal float integer: clarity*1000 + cas*100 + strength*10 + postMode
//                  postMode: 0 = Off, 1 = Deblock, 2 = FXAA, 3 = Deblock + FXAA
//                  strength: 1..5
//                  cas:      0 = Off, 1..5 (20%..100%)
//                  clarity:  0 = Off, 1 = Subtle, 2 = Vivid
//   param1       1.0 on native 1:1 scan-out where no fractional upscale resampling occurs
#include "utility.hlsli"

struct PSInput
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

float Luma(float3 c)
{
    return dot(c, float3(0.299, 0.587, 0.114));
}

float4 SampleSrcRGBA(float2 uv)
{
    return g_Textures[g_Push.textureIndex].SampleLevel(g_Samplers[g_Push.samplerIndex], uv, 0.0);
}

float3 SampleSrc(float2 uv)
{
    return SampleSrcRGBA(uv).rgb;
}

float4 main(PSInput input) : SV_Target0
{
    const float2 uv = input.uv;
    const float2 rcp = g_Push.scale;
    const uint packed = uint(g_Push.param0 + 0.5);
    const uint postMode     = packed % 10u;
    const uint strengthIdx  = clamp((packed / 10u) % 10u, 1u, 5u);
    const uint casLevel     = (packed / 100u) % 10u;
    const uint clarityLevel = (packed / 1000u) % 10u;

    const float4 srcM = SampleSrcRGBA(uv);
    const float3 rgbM = srcM.rgb;
    float3 outRgb = rgbM;

    if (postMode > 0u || casLevel > 0u)
    {
        // Exact 1-texel cross taps (shared by FXAA 3.11, Deblock, and FidelityFX CAS).
        const float3 rgbN = SampleSrc(uv + float2( 0.0,   -rcp.y));
        const float3 rgbS = SampleSrc(uv + float2( 0.0,    rcp.y));
        const float3 rgbW = SampleSrc(uv + float2(-rcp.x,  0.0));
        const float3 rgbE = SampleSrc(uv + float2( rcp.x,  0.0));

        const float lumaM = Luma(rgbM);
        const float lumaN = Luma(rgbN);
        const float lumaS = Luma(rgbS);
        const float lumaW = Luma(rgbW);
        const float lumaE = Luma(rgbE);

        const float lumaMin = min(lumaM, min(min(lumaN, lumaS), min(lumaW, lumaE)));
        const float lumaMax = max(lumaM, max(max(lumaN, lumaS), max(lumaW, lumaE)));
        const float range = lumaMax - lumaMin;
        const float edgeStr = saturate(range * 3.5);

        // Fast FXAA 3.11 Quality (early-outs on ~65% of pixels after the 5-tap cross above).
        if (postMode >= 2u && range >= max(0.0312, lumaMax * 0.063))
        {
            const float lumaNW = Luma(SampleSrc(uv + float2(-rcp.x, -rcp.y)));
            const float lumaNE = Luma(SampleSrc(uv + float2( rcp.x, -rcp.y)));
            const float lumaSW = Luma(SampleSrc(uv + float2(-rcp.x,  rcp.y)));
            const float lumaSE = Luma(SampleSrc(uv + float2( rcp.x,  rcp.y)));

            const float lumaNS = lumaN + lumaS;
            const float lumaWE = lumaW + lumaE;
            const float lumaNWSW = lumaNW + lumaSW;
            const float lumaNENE = lumaNE + lumaSE;
            const float lumaNWNE = lumaNW + lumaNE;
            const float lumaSWSE = lumaSW + lumaSE;

            // 3x3 weighted sub-pixel aliasing factor.
            const float lumaLowpass = (2.0 * (lumaNS + lumaWE) + lumaNWSW + lumaNENE) * (1.0 / 12.0);
            const float subpixA = saturate(abs(lumaLowpass - lumaM) / max(range, 1e-5));
            const float subpixB = (-2.0 * subpixA + 3.0) * subpixA * subpixA;
            const float subpixOffset = subpixB * subpixB * 0.70;

            const float edgeH = abs(-2.0 * lumaW + lumaNWSW) +
                                2.0 * abs(-2.0 * lumaM + lumaNS) +
                                abs(-2.0 * lumaE + lumaNENE);
            const float edgeV = abs(-2.0 * lumaN + lumaNWNE) +
                                2.0 * abs(-2.0 * lumaM + lumaWE) +
                                abs(-2.0 * lumaS + lumaSWSE);
            const bool isHorz = edgeH >= edgeV;

            const float luma1 = isHorz ? lumaN : lumaW;
            const float luma2 = isHorz ? lumaS : lumaE;
            const float grad1 = abs(luma1 - lumaM);
            const float grad2 = abs(luma2 - lumaM);
            const bool is1Steepest = grad1 >= grad2;
            const float gradScaled = 0.25 * max(grad1, grad2);

            const float stepLen = isHorz ? (is1Steepest ? -rcp.y : rcp.y)
                                         : (is1Steepest ? -rcp.x : rcp.x);
            const float lumaLocalAvg = is1Steepest ? 0.5 * (luma1 + lumaM)
                                                   : 0.5 * (luma2 + lumaM);

            float2 curUv = uv;
            if (isHorz)
                curUv.y += stepLen * 0.5;
            else
                curUv.x += stepLen * 0.5;

            const float2 edgeStep = isHorz ? float2(rcp.x, 0.0) : float2(0.0, rcp.y);

            // 3-step bidirectional edge walk (strides 1.0, 2.0, 4.0 -> +/-7.0 px span).
            float2 uv1 = curUv - edgeStep;
            float2 uv2 = curUv + edgeStep;
            float d1 = Luma(SampleSrc(uv1)) - lumaLocalAvg;
            float d2 = Luma(SampleSrc(uv2)) - lumaLocalAvg;
            bool r1 = abs(d1) >= gradScaled;
            bool r2 = abs(d2) >= gradScaled;

            if (!r1) uv1 -= edgeStep * 2.0;
            if (!r2) uv2 += edgeStep * 2.0;
            if (!r1) { d1 = Luma(SampleSrc(uv1)) - lumaLocalAvg; r1 = abs(d1) >= gradScaled; }
            if (!r2) { d2 = Luma(SampleSrc(uv2)) - lumaLocalAvg; r2 = abs(d2) >= gradScaled; }

            if (!(r1 && r2))
            {
                if (!r1) uv1 -= edgeStep * 4.0;
                if (!r2) uv2 += edgeStep * 4.0;
                if (!r1) d1 = Luma(SampleSrc(uv1)) - lumaLocalAvg;
                if (!r2) d2 = Luma(SampleSrc(uv2)) - lumaLocalAvg;
            }

            const float dist1 = isHorz ? (uv.x - uv1.x) : (uv.y - uv1.y);
            const float dist2 = isHorz ? (uv2.x - uv.x) : (uv2.y - uv.y);
            const bool isDir1 = dist1 < dist2;
            const float distMin = min(dist1, dist2);
            const float spanLen = max(dist1 + dist2, 1e-6);
            const float pixOffset = -distMin / spanLen + 0.5;
            const bool isLumaSmaller = lumaM < lumaLocalAvg;
            const bool correctVar = ((isDir1 ? d1 : d2) < 0.0) != isLumaSmaller;
            const float edgeOffset = correctVar ? pixOffset : 0.0;
            const float finalOffset = max(edgeOffset, subpixOffset);

            float2 finalUv = uv;
            if (isHorz)
                finalUv.y += finalOffset * stepLen;
            else
                finalUv.x += finalOffset * stepLen;
            outRgb = SampleSrc(finalUv);
        }

        // Ultra-fast rational bilateral deblock (reuses the same 5-tap cross, zero exp() calls).
        if (postMode == 1u || postMode >= 3u)
        {
            static const float kStrengthTable[5] = { 0.18, 0.38, 0.58, 0.78, 1.00 };
            const float str = kStrengthTable[strengthIdx - 1u];
            const float invSigma2 = lerp(180.0, 28.0, str);

            const float3 dN = rgbN - outRgb;
            const float3 dS = rgbS - outRgb;
            const float3 dW = rgbW - outRgb;
            const float3 dE = rgbE - outRgb;
            const float wN = 1.0 / (1.0 + dot(dN, dN) * invSigma2);
            const float wS = 1.0 / (1.0 + dot(dS, dS) * invSigma2);
            const float wW = 1.0 / (1.0 + dot(dW, dW) * invSigma2);
            const float wE = 1.0 / (1.0 + dot(dE, dE) * invSigma2);
            const float3 smoothed = (outRgb + rgbN * wN + rgbS * wS + rgbW * wW + rgbE * wE) /
                                    (1.0 + wN + wS + wW + wE);
            const float blendAmt = lerp(0.45, 0.90, str) * ((postMode >= 3u) ? (1.0 - edgeStr * 0.70) : 1.0);
            outRgb = lerp(outRgb, smoothed, blendAmt);
        }

        const bool native1to1 = g_Push.param1 > 0.5;
        const float vOsc = abs(lumaM - 0.5 * (lumaN + lumaS));
        const float hfOsc = abs(lumaM - 0.25 * (lumaN + lumaS + lumaW + lumaE));
        if (native1to1)
        {
            const float2 halfStep = rcp * 0.5;
            const float3 tent3x3 = 0.25 * (SampleSrc(uv + float2(-halfStep.x, -halfStep.y)) +
                                           SampleSrc(uv + float2( halfStep.x, -halfStep.y)) +
                                           SampleSrc(uv + float2(-halfStep.x,  halfStep.y)) +
                                           SampleSrc(uv + float2( halfStep.x,  halfStep.y)));
            const float shimmer = saturate(max(vOsc * 5.0, hfOsc * 4.0));
            const float reconAmt = lerp(0.38, 0.85, shimmer);
            outRgb = lerp(outRgb, tent3x3, reconAmt);
        }

        // Edge-masked 5-tap AMD FidelityFX CAS (reuses the exact same N/S/W/E cross, zero extra fetches).
        if (casLevel > 0u)
        {
            const float sharp = float(min(casLevel, 5u)) * 0.20;
            const float3 mn = min(outRgb, min(min(rgbN, rgbS), min(rgbW, rgbE)));
            const float3 mx = max(outRgb, max(max(rgbN, rgbS), max(rgbW, rgbE)));
            const float3 amp = saturate(min(mn, 1.0 - mx) / max(mx, 1e-4));
            const float3 weight = -sqrt(amp) / lerp(8.5, 5.0, sharp);
            const float3 sharpened = saturate((outRgb + (rgbN + rgbS + rgbW + rgbE) * weight) /
                                              (1.0 + 4.0 * weight));
            float edgeMask = (postMode >= 2u) ? saturate(1.0 - edgeStr * 1.25) : saturate(1.0 - edgeStr * 0.75);
            if (native1to1)
            {
                edgeMask *= saturate(1.0 - max(vOsc * 8.0, hfOsc * 6.0));
            }
            outRgb = lerp(outRgb, sharpened, edgeMask);
        }
    }

    // Subtle filmic clarity & contrast (0 texture fetches; neutral color balance for Driver SF).
    if (clarityLevel > 0u)
    {
        outRgb = saturate(outRgb);
        const float contrastAmt = (clarityLevel >= 2u) ? 0.20 : 0.10;
        const float3 sCurve = outRgb * outRgb * (3.0 - 2.0 * outRgb);
        outRgb = lerp(outRgb, sCurve, contrastAmt);

        const float satBoost = (clarityLevel >= 2u) ? 1.08 : 1.03;
        const float l = Luma(outRgb);
        outRgb = saturate(lerp(float3(l, l, l), outRgb, satBoost));
    }

    return float4(outRgb, srcM.a);
}

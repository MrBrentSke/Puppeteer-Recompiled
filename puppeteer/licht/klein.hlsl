float4 main(PSInput input) : SV_TARGET {
    float2 uv = input.t0.xy, d = c[3].zw * 0.5; float3 s = 0.0;
    [unroll] for (int y = -1; y <= 1; y += 2) [unroll] for (int x = -1; x <= 1; x += 2) { float3 k = rsx_tex0.SampleLevel(rsx_samp[0], uv + float2(x, y) * d, 0.0).rgb;
        if (c[3].x > 0.5) { k = lin(k); float l = max(k.r, max(k.g, k.b)); k *= smoothstep(0.30, 0.95, l) * (1.0 + 1.5 * l); } s += k; }
    s *= 0.25; if (c[3].x > 0.5) s += rsx_tex1.SampleLevel(rsx_samp[1], uv, 0.0).rgb * 0.35; return float4(s, 1.0);
}

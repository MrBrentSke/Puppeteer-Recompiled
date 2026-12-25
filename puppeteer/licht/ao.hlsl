float4 main(PSInput input) : SV_TARGET {
    int N = c[1].w > 1.5 ? 28 : 14; float2 uv = input.t0.xy; float z = diepte(uv); if (z > 95.0) return float4(0, 0, 0, 1);
    float3 P = plek(uv, z), R = richting(uv); float straal = 1.5, dicht = 0.0; float3 gi = 0.0; float gw = 0.0;
    float r0 = ruis(input.position.xy), r1 = ruis(input.position.yx + 37.0); float2 px = straal / (z * 2.0) / c[0].zw; px = min(px, 0.22);
    [loop] for (int i = 0; i < N; i++) {
        float f = (i + r1) / N; float a = (i + r0) * 2.39996323 + r0 * 6.2831; float2 q = uv + float2(cos(a), sin(a)) * px * f;
        if (any(q < 0.0) || any(q > 1.0)) continue;
        float3 d = plek(q, diepte(q)) - P; float l2 = dot(d, d), l = sqrt(l2) + 1e-4; float3 k = d / l;
        float hoek = max(0.0, dot(R, k) - 0.06); float val = saturate(1.0 - l2 / (straal * straal));
        dicht += hoek * val;
        float ver = saturate(1.0 - l2 / 20.0); float g = max(0.0, dot(R, k)) * saturate(0.3 + dot(richting(q), -k)) * ver;
        gi += lin(rsx_tex0.SampleLevel(rsx_samp[0], q, 0.0).rgb) * g; gw += 1.0;
    }
    float ao = saturate(1.0 - dicht * 2.2 / N); return float4(gi / max(gw, 1.0) * 2.5, max(pow(ao, 1.25), 0.34));
}

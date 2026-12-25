float4 main(PSInput input) : SV_TARGET {
    float2 uv = input.t0.xy; float z = diepte(uv); if (z > 90.0) return 0.0; float3 P = plek(uv, z), N = richting(uv), V = normalize(P);
    float4 g = rsx_tex3.SampleLevel(rsx_samp[3], uv, 0.0); float sp = rsx_tex4.SampleLevel(rsx_samp[4], uv, 0.0).a;
    float fr = 0.06 + 0.94 * pow(1.0 - saturate(dot(-V, N)), 4.0); float kracht = fr * saturate(0.25 + sp * 1.5) * saturate(g.z * 1.6); if (kracht < 0.01) return 0.0;
    float3 R = reflect(V, N); if (R.z > 0.6) return 0.0; float st = 0.12, t = 0.12 * (0.5 + ruis(input.position.xy));
    [loop] for (int i = 0; i < (c[1].w > 1.5 ? 40 : 22); i++) { float3 q = P + N * 0.03 + R * t; if (q.z > -0.2) break; float2 s = scherm(q); if (any(s < 0.0) || any(s > 1.0)) break; float d = -q.z - diepte(s);
        if (d > 0.0 && d < 0.35 + st * 1.5) { float2 e = saturate((0.5 - abs(s - 0.5)) * 8.0); return float4(lin(rsx_tex0.SampleLevel(rsx_samp[0], s, 0.0).rgb) * kracht * e.x * e.y * saturate(1.5 - t / 9.0), 1.0); }
        st *= c[1].w > 1.5 ? 1.09 : 1.17; t += st; }
    return 0.0;
}

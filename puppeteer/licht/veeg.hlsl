float4 main(PSInput input) : SV_TARGET {
    float2 uv = input.t0.xy; float z = diepte(uv); float4 s = 0.0; float w = 0.0;
    [loop] for (int i = -5; i <= 5; i++) { float2 q = uv + c[3].xy * c[0].xy * i; float d = abs(diepte(q) - z); float k = exp(-i * i / 14.0) * exp(-d * d / (0.02 + 0.0012 * z * z)); s += rsx_tex0.SampleLevel(rsx_samp[0], q, 0.0) * k; w += k; }
    return s / w;
}

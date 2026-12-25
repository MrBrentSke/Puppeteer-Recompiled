float4 main(PSInput input) : SV_TARGET {
    float2 uv = input.t0.xy, d = c[3].zw; float3 s = 0.0; 
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++) s += rsx_tex1.SampleLevel(rsx_samp[1], uv + float2(x, y) * d, 0.0).rgb * (2 - abs(x)) * (2 - abs(y));
    return float4(rsx_tex0.SampleLevel(rsx_samp[0], uv, 0.0).rgb + s / 16.0, 1.0);
}

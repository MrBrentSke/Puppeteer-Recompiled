float3 film(float3 x) { float3 h = max(x - 0.55, 0.0); return min(x, 0.55) + 0.45 * (1.0 - exp(-h / 0.45)); }   /* alleen het felste deel zacht laten uitlopen */
float4 main(PSInput input) : SV_TARGET {
    float2 uv = input.t0.xy; float4 o4 = rsx_tex0.SampleLevel(rsx_samp[0], uv, 0.0); float z = diepte(uv);
    /* half formaat netjes op de randen van het volle beeld leggen */
    float4 ag = 0.0; float3 bu = 0.0, sp = 0.0; float W = 0.0;
    [loop] for (int i = 0; i < 4; i++) { float2 q = uv + (float2(i & 1, i >> 1) - 0.5) * c[0].xy; float k = 1.0 / (0.02 + abs(diepte(q) - z)); ag += rsx_tex2.SampleLevel(rsx_samp[2], q, 0.0) * k; bu += rsx_tex3.SampleLevel(rsx_samp[3], q, 0.0).rgb * k; sp += rsx_tex4.SampleLevel(rsx_samp[4], q, 0.0).rgb * k; W += k; }
    ag /= W; bu /= W; sp /= W;
    /* vlakke waas eruit: wat overal evenveel hangt is mist, geen bundel; en de rest krijgt de tint van de scene */
    float3 gem = 0.0; [loop] for (int j = 0; j < 20; j++) gem += rsx_tex3.SampleLevel(rsx_samp[3], float2(0.14 + 0.18 * (j % 5), 0.16 + 0.2 * (j / 5)), 0.0).rgb; gem /= 20.0;
    float voor = max(bu.r, max(bu.g, bu.b)), g1 = max(gem.r, max(gem.g, gem.b)); bu *= max(voor - 0.85 * g1, 0.0) / max(voor, 1e-4) * 1.25;
    float3 tint = rsx_tex6.SampleLevel(rsx_samp[6], uv, 0.0).rgb + 0.02; tint /= max(tint.r, max(tint.g, tint.b)); bu *= lerp(1.0.xxx, tint, 0.5);
    float3 k = lin(o4.rgb); float L = dot(k, float3(0.2126, 0.7152, 0.0722));
    /* scherptediepte: het speelvlak blijft scherp */
    float3 alb = lin(rsx_tex7.SampleLevel(rsx_samp[7], uv, 0.0).rgb);
    float ao = lerp(1.0, ag.a, c[2].x); ao = lerp(ao, 1.0, saturate(L * 0.7));
    k = k * ao + ag.rgb * alb * 3.2 * c[2].x; k += sp * c[2].z; k += bu;
    k += rsx_tex5.SampleLevel(rsx_samp[5], uv, 0.0).rgb * 0.042 * c[2].z;
    k += 0.10 * k * saturate(1.0 - L * 14.0) + alb * 0.002;     /* heel donkere delen een tikje oplichten */
    k = film(k * lerp(1.16, 1.0, smoothstep(0.35, 0.9, L))); float l2 = dot(k, float3(0.2126, 0.7152, 0.0722));
    k = lerp(l2.xxx, k, 1.10); k = pow(max(k, 0.0), 1.0 / 2.2);
    k = lerp(k, k * k * (3.0 - 2.0 * k), 0.06);
    return float4(k, o4.a);
}

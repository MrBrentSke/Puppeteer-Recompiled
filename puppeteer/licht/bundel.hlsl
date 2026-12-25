/* c4..c7: van camera naar lampbeeld (x, y, z, w), c8 = plek + bereik, c9 = kleur + sterkte, c10 = schaduw?, erbij optellen? */
float h3(float3 p) { p = frac(p * 0.3183099 + 0.1); p *= 17.0; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float wolk(float3 x) { float3 i = floor(x), f = frac(x); f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(lerp(h3(i), h3(i + float3(1,0,0)), f.x), lerp(h3(i + float3(0,1,0)), h3(i + float3(1,1,0)), f.x), f.y), lerp(lerp(h3(i + float3(0,0,1)), h3(i + float3(1,0,1)), f.x), lerp(h3(i + float3(0,1,1)), h3(i + float3(1,1,1)), f.x), f.y), f.z); }
float4 main(PSInput input) : SV_TARGET {
    float2 uv = input.t0.xy; float4 al = c[10].y > 0.5 ? rsx_tex0.SampleLevel(rsx_samp[0], uv, 0.0) : float4(0, 0, 0, 1);
    float ver = length(c[8].xyz); bool zon = ver > 60.0; if (c[9].w <= 0.0 || zon || ver < 4.0) return al;
    float z = min(diepte(uv), 45.0); float3 d = plek(uv, 1.0); float a = 1.0, b = z;      /* punt = d * t, t = diepte */
    float4 k0 = float4(c[4].w, c[5].w, 0.0, c[7].w), k1 = float4(dot(c[4].xyz, d), dot(c[5].xyz, d), 0.0, dot(c[7].xyz, d));
    float2 v[5]; v[0] = float2(k0.x, k1.x); v[1] = float2(k0.w - k0.x, k1.w - k1.x); v[2] = float2(k0.y, k1.y); v[3] = float2(k0.w - k0.y, k1.w - k1.y); v[4] = float2(k0.w - 0.2, k1.w);
    [loop] for (int i = 0; i < 5; i++) { if (abs(v[i].y) < 1e-6) { if (v[i].x < 0.0) return al; } else { float t = -v[i].x / v[i].y; if (v[i].y > 0.0) a = max(a, t); else b = min(b, t); } }
    if (b <= a) return al;
    int M = c[1].w > 1.5 ? 36 : 18; float3 som = 0.0; float st = (b - a) / M, r = ruis(input.position.xy);
    [loop] for (int n = 0; n < M; n++) {
        float t = a + (n + r) * st; float3 p = d * t; float4 q = float4(dot(c[4], float4(p, 1)), dot(c[5], float4(p, 1)), dot(c[6], float4(p, 1)), dot(c[7], float4(p, 1))); float2 s = q.xy / q.w;
        float vrij = 1.0; if (c[10].x > 0.5) { uint w, h; rsx_tex3.GetDimensions(w, h); vrij = q.z / q.w <= rsx_tex3.Load(int3(int2(saturate(s) * float2(w - 1, h - 1)), 0)).x + 0.0005 ? 1.0 : 0.0; }
        if (vrij <= 0.0) continue;
        float af = zon ? 0.0 : length(p - c[8].xyz); float zwak = c[8].w > 0.0 && !zon ? saturate(1.0 - pow(saturate(af / max(c[8].w, 0.1)), 4.0)) : 1.0;
        float stof = 0.55 + 0.9 * wolk(p * 0.55 + float3(c[1].z * 0.12, c[1].z * 0.05, 0));
        som += rsx_tex2.SampleLevel(rsx_samp[2], s, 0.0).rgb * zwak * stof / (1.0 + 0.012 * af * af);
    }
    float smal = (c[10].x > 0.5 ? 1.0 : smoothstep(1.2, 4.5, c[10].z)); float dicht = zon ? 0.012 : c[10].x > 0.5 ? 0.020 : 0.010;
    float3 bij = lin(saturate(c[9].rgb)) * min(c[9].w, 3.0) * som * st * dicht * smal * c[2].y; return float4(al.rgb + bij / (1.0 + 13.0 * max(bij.r, max(bij.g, bij.b))), 1.0);
}

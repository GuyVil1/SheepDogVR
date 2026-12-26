/* VR experimental vertex shader for historical game geometry.
 * The fragment stage remains the existing game shader: texture, blend-related
 * inputs, fog and alpha-test behavior are deliberately shared. */
#ifdef __spirv__
#define VK_BINDING(slot, set) [[vk::binding(slot, set)]]
#else
#define VK_BINDING(slot, set)
#endif

VK_BINDING(0, 1) cbuffer VSParams : register(b0, space1)
{
    float4x4 mvp;
};

struct VSIn {
    float3 pos : TEXCOORD0;
    float4 diffuse : TEXCOORD1;
    float4 specular : TEXCOORD2;
    float2 uv : TEXCOORD3;
};

struct VSOut {
    float4 diffuse : TEXCOORD0;
    float4 specular : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float4 pos : SV_Position;
};

VSOut VSMain(VSIn i)
{
    VSOut o;
    /* SDL's validated cube shader uses matrix-left multiplication. The CPU
     * matrices are laid out for this convention; reversing the operands makes
     * the historical geometry effectively camera-stabilized in VR. */
    o.pos = mul(mvp, float4(i.pos, 1.0));
    o.diffuse = i.diffuse.zyxw;
    o.specular = i.specular.zyxw;
    o.uv = i.uv;
    return o;
}

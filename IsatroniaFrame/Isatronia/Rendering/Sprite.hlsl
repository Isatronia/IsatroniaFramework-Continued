//--------------------------------------------------------------------------------------
// File: Sprite.hlsl
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Textured 2D sprite and bitmap debug-text shader for D3D12Renderer.
//--------------------------------------------------------------------------------------

cbuffer SpriteConstants : register(b0)
{
    float gViewportWidth;
    float gViewportHeight;
    uint gSamplerMode; // 0 = point-wrap (s0), 1 = linear-clamp (s1)
    float gProgress;
};

Texture2D<float4> gTexture : register(t0);
Texture2D<float4> gSecondTexture : register(t1);
SamplerState gPointWrap : register(s0);
SamplerState gLinearClamp : register(s1);

struct VSInput
{
    float2 posPx : POSITION;
    float2 uv : TEXCOORD0;
    float4 tint : COLOR0;
};

struct PSInput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 tint : COLOR0;
};

PSInput VSMain(VSInput input)
{
    PSInput output;
    output.position.x = (input.posPx.x / gViewportWidth) * 2.0f - 1.0f;
    output.position.y = 1.0f - (input.posPx.y / gViewportHeight) * 2.0f;
    output.position.z = 0.0f;
    output.position.w = 1.0f;
    output.uv = input.uv;
    output.tint = input.tint;
    return output;
}

float4 PSMain(PSInput input) : SV_TARGET
{
    float4 texColor;
    if (0u == gSamplerMode)
    {
        texColor = gTexture.Sample(gPointWrap, input.uv);
    }
    else
    {
        texColor = gTexture.Sample(gLinearClamp, input.uv);
    }
    return texColor * input.tint;
}

float4 PSCrossfade(PSInput input) : SV_TARGET
{
    float4 a = gTexture.Sample(gPointWrap, input.uv);
    float4 b = gSecondTexture.Sample(gPointWrap, input.uv);
    return lerp(float4(a.rgb * a.a, a.a), float4(b.rgb * b.a, b.a), gProgress);
}

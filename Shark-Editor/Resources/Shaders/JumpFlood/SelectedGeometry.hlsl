#pragma layout : renderpass

// Implemented based on this article
// https://bgolus.medium.com/the-quest-for-very-wide-outlines-ba82ed442cd9

#pragma stage : vertex

#include "Core/Bindings/Camera.hlsl"
#include "Core/Bindings/Mesh.hlsl"

struct VertexInput
{
    float3 Position : Position;
    float3 Normal : Normal;
    float3 Tangent : Tangent;
    float3 Bitangent : Bitangent;
    float2 Texcoord : Texcoord;
};

float4 main(VertexInput Input) : SV_Position
{
    return mul(u_Camera.ViewProjection, mul(u_MeshData.Transform, float4(Input.Position, 1.0f)));
}

#pragma stage : pixel

float4 main() : SV_Target
{
    return (float4)1.0f;
}

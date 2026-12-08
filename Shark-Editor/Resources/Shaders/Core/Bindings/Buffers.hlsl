#pragma once

#include "Camera.hlsl"
#include "Mesh.hlsl"

 //////////////////////////
/// ==== Bindings ==== ///
//
// space1:
//  - pc
//  - b0-b1
//  - t0-t1
// 

struct PointLight
{
    float3 Position;
    float Intensity;
    float3 Radiance;
    float Radius;
    float Falloff;
    float P0, P1, P2;
};

struct DirectionalLight
{
    float4 Radiance;
    float3 Direction;
    float Intensity;
};

struct Scene
{
    uint PointLightCount;
    uint DirectionalLightCount;
    float EnvironmentMapIntensity;
    float P0;
};

// 
// Defined in Camera.hlsl
// 
// ConstantBuffer<Camera> u_Camera : register(b0, space1);
// 

// 
// Defined in Mesh.hlsl
// 
// [[vk::push_constant]]
// ConstantBuffer<MeshData> u_MeshData : register(b0, space0);
// 
// StructuredBuffer<BoneTransforms> u_BoneTransforms : register(t2, space1);
// 

ConstantBuffer<Scene> u_Scene : register(b1, space1);
StructuredBuffer<PointLight> u_PointLights : register(t0, space1);
StructuredBuffer<DirectionalLight> u_DirectionalLights : register(t1, space1);

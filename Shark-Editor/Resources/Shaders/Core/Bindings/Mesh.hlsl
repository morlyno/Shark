#pragma once

struct MeshData
{
    matrix Transform;
    uint BoneBase;
    uint BoneStride;
    uint ID;
    float P0;
};

struct BoneTransforms
{
    matrix Transform;
};

[[vk::push_constant]]
ConstantBuffer<MeshData> u_MeshData : register(b0, space0);

StructuredBuffer<BoneTransforms> u_BoneTransforms : register(t2, space1);

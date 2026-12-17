// Draws the meshes into the voxels of a cascade of the global illumination, one instance a draw: three times each, along the three
// axes, every triangle staying only in the one it faces the most. Nothing is drawn but the voxels, written by the fragments.

import common;
import geometry;
import surface_details;
import voxels;

// DrawData::cascade is the cascade, and objectId whether the surface is drawn on both sides.
[[vk::push_constant]]
ConstantBuffer<DrawData> draw;

struct VoxelVertex
{
    float4 position : SV_Position;
    // In voxels from the corner of the cascade.
    float3 grid : TEXCOORD0;
    float3 normal : NORMAL;
    float4 color : COLOR;
    float2 uv : TEXCOORD1;
    nointerpolation uint axis : AXIS;
};

[shader("vertex")]
VoxelVertex vertexMain(uint vertexIndex : SV_VertexID, uint axis : SV_InstanceID)
{
    const VoxelCascade cascade = draw.scene->globalIllumination->cascades[draw.cascade];
    const Vertex vertex = draw.vertices[vertexIndex];
    const Material material = draw.scene->materials[draw.material];
    VoxelVertex output;
    output.grid = (mul(draw.world, float4(vertex.position, 1.0)).xyz - cascade.origin) / cascade.cellSize;
    output.position = alongAxis(output.grid, axis);
    output.normal = transformNormal(draw.world, vertex.normal);
    output.uv = float2(vertex.u, vertex.v);
    output.color = float4(1.0);
    if ((material.features & featureUvTransform) != 0)
    {
        const float4 transform = draw.scene->materialParameters[material.parameterOffset];
        output.uv = output.uv * transform.xy + transform.zw;
    }
    if ((material.features & featureVertexColor) != 0)
    {
        float2 uv2;
        vertexExtra(draw.vertices, draw.extras, vertexIndex, uv2, output.color);
    }
    output.axis = axis;
    return output;
}

[shader("fragment")]
void fragmentMain(VoxelVertex input)
{
    let material = draw.scene->materials[draw.material];
    const float4 baseColor = material.baseColorFactor * sampleTexture(material.baseColorTexture, input.uv) * input.color;
    const float3 emission = material.emissiveFactor * sampleTexture(material.emissiveTexture, input.uv).rgb;
    const float3 across = cross(ddx(input.grid), ddy(input.grid));
    if (material.alphaMode == alphaModeMask && baseColor.a < material.alphaCutoff)
    {
        discard;
    }
    const VoxelCascade cascade = draw.scene->globalIllumination->cascades[draw.cascade];
    if ((material.features & featureUnshaded) != 0)
    {
        // A sign: it shows its colour whatever the light, and gives as much.
        writeVoxel(cascade, input.grid, across, input.normal, input.axis, float3(0.0), baseColor.rgb + emission, draw.objectId != 0);
        return;
    }
    writeVoxel(cascade, input.grid, across, input.normal, input.axis, baseColor.rgb, emission, draw.objectId != 0);
}

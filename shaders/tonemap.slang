// Maps the exposed high dynamic range scene color to the display. An sRGB swapchain encodes the
// output itself; for one that does not, it is encoded here.

import common;
import tonemapping;

struct TonemapData
{
    // 0 AgX, 1 Khronos PBR Neutral, 2 ACES, 3 none.
    uint tonemapper;
    // How much of the halo of bright things is added back to the image.
    float bloom;
    // How dark the corners of the image become, from 0 to 1.
    float vignette;
    // How much noise is added to every pixel.
    float grain;
    // How far, in texture coordinates, red and blue are pulled apart at the edges.
    float chromatic;
    // Moves the noise from one frame to the next.
    float time;
    // The table of colors, and how many steps it has; a size of 0 leaves the image alone.
    uint colorTable;
    float colorTableSize;
    // The size of the image drawn into, smaller than the scene for a capture.
    float targetWidth;
    float targetHeight;
    // 1 when the image drawn into does not encode sRGB itself.
    uint encode;
    // The colour grading: saturation and contrast (1 leaves them), the filter the colours are
    // multiplied by, and the factors of the white balance on the cones of the eye.
    float saturation;
    float contrast;
    float filterRed;
    float filterGreen;
    float filterBlue;
    float balanceLong;
    float balanceMedium;
    float balanceShort;
    // The corner of the rectangle of the image the scene is stretched over, whose size is the target size above, and 1
    // when its pixels are stretched as squares, for pixel art, rather than blended.
    float originX;
    float originY;
    uint nearest;
    // The colour shown as it is where nothing of the scene was drawn, as the alpha of the image says, in the light of the
    // display, when clearShown is 1; and 1 when FXAA smooths the edges.
    float clearRed;
    float clearGreen;
    float clearBlue;
    uint clearShown;
    uint screenAntialiasing;
};

[[vk::push_constant]]
ConstantBuffer<TonemapData> settings;

struct VertexOutput
{
    float4 position : SV_Position;
};

[shader("vertex")]
VertexOutput vertexMain(uint vertexIndex : SV_VertexID)
{
    VertexOutput output;
    output.position = float4(fullscreenUv(vertexIndex) * 2.0 - 1.0, 0.0, 1.0);
    return output;
}

// The table of colours, among the textures of the scene.
struct BindlessTable : IColorTable
{
    uint slot;

    float3 read(float2 uv)
    {
        return textures[NonUniformResourceIndex(slot)].Sample(clampSampler, uv).rgb;
    }
};

// The image of the scene, for FXAA.
struct ResolvedImage : IFxaaImage
{
    float3 read(float2 uv)
    {
        return resolvedTexture.SampleLevel(clampSampler, uv, 0.0).rgb;
    }
};

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target
{
    uint imageWidth;
    uint imageHeight;
    resolvedTexture.GetDimensions(imageWidth, imageHeight);
    // A capture draws the whole scene into a smaller image, and a scene drawn in fewer pixels is
    // stretched over the window: both sample it rather than read its pixels one for one.
    const float2 targetSize = float2(settings.targetWidth, settings.targetHeight);
    const bool resized = targetSize.x != float(imageWidth) || targetSize.y != float(imageHeight);
    // From the corner of the rectangle the scene is stretched over.
    const float2 position = input.position.xy - float2(settings.originX, settings.originY);
    const float2 imageUv = (position + 0.5) / targetSize;
    // The middle of the image, from which the corners are measured.
    const float2 fromMiddle = imageUv - 0.5;

    // Where in the image of the scene the pixel reads, and how much of it the scene covers.
    const float2 imageSize = float2(float(imageWidth), float(imageHeight));
    const float2 sourceUv = resized ? position / targetSize : (floor(position) + 0.5) / imageSize;
    float coverage = resolvedTexture.SampleLevel(clampSampler, sourceUv, 0.0).a;
    float3 color;
    if (settings.chromatic > 0.0)
    {
        // Lenses bend the colors apart, the more so away from the middle.
        const float2 shift = fromMiddle * settings.chromatic;
        color = float3(resolvedTexture.Sample(clampSampler, imageUv + shift).r,
                       resolvedTexture.Sample(clampSampler, imageUv).g,
                       resolvedTexture.Sample(clampSampler, imageUv - shift).b);
    }
    else if (resized && settings.nearest != 0)
    {
        // Every pixel of the scene a square of the window.
        const float2 texel = floor(position / targetSize * imageSize);
        const float4 pixel = resolvedTexture.Load(int3(int2(min(texel, imageSize - 1.0)), 0));
        color = pixel.rgb;
        coverage = pixel.a;
    }
    else if (settings.screenAntialiasing != 0)
    {
        ResolvedImage image;
        color = fxaa(image, sourceUv, 1.0 / imageSize);
    }
    else if (resized)
    {
        color = resolvedTexture.Sample(clampSampler, position / targetSize).rgb;
    }
    else
    {
        color = resolvedTexture.Load(int3(int2(position), 0)).rgb;
    }
    color = max(color, float3(0.0));
    if (settings.bloom > 0.0)
    {
        color += max(bloomChain[0].Sample(clampSampler, imageUv).rgb, float3(0.0)) * settings.bloom;
    }
    color = grade(color, float3(settings.balanceLong, settings.balanceMedium, settings.balanceShort),
                  float3(settings.filterRed, settings.filterGreen, settings.filterBlue), settings.contrast,
                  settings.saturation);
    float3 mapped = tonemap(color, settings.tonemapper);
    if (settings.colorTableSize > 1.0)
    {
        BindlessTable table;
        table.slot = settings.colorTable;
        mapped = applyColorTable(table, mapped, settings.colorTableSize);
    }
    if (settings.vignette > 0.0)
    {
        // Darkens with the square of the distance to the middle, as a lens does.
        const float distance = saturate(length(fromMiddle) * 1.4142136);
        mapped *= 1.0 - settings.vignette * distance * distance;
    }
    if (settings.grain > 0.0)
    {
        // Film grain: a little noise, stronger in the shadows where the eye forgives it.
        const float noise = frac(sin(dot(input.position.xy + settings.time,
                                         float2(12.9898, 78.233))) *
                                 43758.5453) -
                            0.5;
        const float luminance = dot(mapped, float3(0.2126, 0.7152, 0.0722));
        mapped += noise * settings.grain * (1.0 - luminance * 0.7);
    }
    mapped = saturate(mapped);
    // Where nothing was drawn, the colour of the project as it is, past the light of the scene.
    if (settings.clearShown != 0)
    {
        mapped = lerp(float3(settings.clearRed, settings.clearGreen, settings.clearBlue), mapped, saturate(coverage));
    }
    if (settings.encode != 0)
    {
        mapped = float3(encodeChannel(mapped.r), encodeChannel(mapped.g), encodeChannel(mapped.b));
    }
    return float4(mapped, 1.0);
}

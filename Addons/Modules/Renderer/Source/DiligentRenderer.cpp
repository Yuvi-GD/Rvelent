#include "Addons/Modules/Renderer/Source/DiligentRenderer.h"
#include "Core/Diagnostics/Log.h"
#include "Core/IO/VFS.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#if defined(_WIN32)
    #include <Graphics/GraphicsEngineD3D12/interface/EngineFactoryD3D12.h>
#endif
#if defined(VULKAN_SUPPORTED) && VULKAN_SUPPORTED
    #include <Graphics/GraphicsEngineVulkan/interface/EngineFactoryVk.h>
#endif
#include <Graphics/GraphicsTools/interface/MapHelper.hpp>

namespace Rvelent {

    namespace {
        constexpr size_t kMaxSceneLights = 4;

        struct GpuLight {
            glm::vec4 posAndType{0.0f};        // xyz = world position, w = 0 Dir / 1 Point / 2 Spot
            glm::vec4 dirAndRange{0.0f};       // xyz = direction, w = range
            glm::vec4 colorAndIntensity{0.0f}; // rgb = color, w = intensity
        };

        struct MeshConstants {
            glm::mat4 worldViewProj;
            glm::mat4 world;
            glm::vec4 cameraPos;
            glm::vec4 baseColor;
            glm::vec4 materialParams; // x = metallic, y = roughness, z = unlit, w = light count
            GpuLight lights[kMaxSceneLights];
        };

        struct SkyConstants {
            glm::mat4 invViewProj;
            glm::vec4 sunDir;
            glm::vec4 skyTint;
        };

        struct GridVertex {
            glm::vec3 pos;
        };

        struct GridConstants {
            glm::mat4 viewProj;
            glm::vec4 cameraPos;
        };

        constexpr const char* kMeshVS = R"(
struct GpuLight {
    float4 PosAndType;
    float4 DirAndRange;
    float4 ColorAndIntensity;
};

cbuffer Constants {
    float4x4 g_WorldViewProj;
    float4x4 g_World;
    float4   g_CameraPos;
    float4   g_BaseColor;
    float4   g_MaterialParams;
    GpuLight g_Lights[4];
};

struct VSInput {
    float3 Pos    : ATTRIB0;
    float3 Normal : ATTRIB1;
    float4 Color  : ATTRIB2;
};

struct PSInput {
    float4 Pos      : SV_POSITION;
    float3 WorldPos : TEXCOORD0;
    float3 Normal   : TEXCOORD1;
    float4 Color    : COLOR0;
};

void main(in VSInput VSIn, out PSInput PSIn) {
    float4 worldPos = mul(float4(VSIn.Pos, 1.0), g_World);
    PSIn.Pos      = mul(float4(VSIn.Pos, 1.0), g_WorldViewProj);
    PSIn.WorldPos = worldPos.xyz;
    PSIn.Normal   = normalize(mul(float4(VSIn.Normal, 0.0), g_World).xyz);
    PSIn.Color    = VSIn.Color * g_BaseColor;
}
)";

        constexpr const char* kMeshPS = R"(
struct GpuLight {
    float4 PosAndType;
    float4 DirAndRange;
    float4 ColorAndIntensity;
};

cbuffer Constants {
    float4x4 g_WorldViewProj;
    float4x4 g_World;
    float4   g_CameraPos;
    float4   g_BaseColor;
    float4   g_MaterialParams;
    GpuLight g_Lights[4];
};

struct PSInput {
    float4 Pos      : SV_POSITION;
    float3 WorldPos : TEXCOORD0;
    float3 Normal   : TEXCOORD1;
    float4 Color    : COLOR0;
};

struct PSOutput {
    float4 Color : SV_TARGET;
};

static const float PI = 3.14159265359;

float DistributionGGX(float NdotH, float roughness) {
    float a  = roughness * roughness;
    float a2 = a * a;
    float d  = (NdotH * NdotH) * (a2 - 1.0) + 1.0;
    return a2 / max(PI * d * d, 0.00001);
}

float GeometrySchlickGGX(float NdotX, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotX / max(NdotX * (1.0 - k) + k, 0.00001);
}

float3 FresnelSchlick(float3 F0, float VdotH) {
    return F0 + (1.0 - F0) * pow(saturate(1.0 - VdotH), 5.0);
}

void main(in PSInput PSIn, out PSOutput PSOut) {
    float3 N = normalize(PSIn.Normal);
    float3 V = normalize(g_CameraPos.xyz - PSIn.WorldPos);
    float3 albedo = saturate(PSIn.Color.rgb);

    float metallic   = saturate(g_MaterialParams.x);
    float roughness  = clamp(g_MaterialParams.y, 0.04, 1.0);
    bool  unlit      = g_MaterialParams.z > 0.5;
    int   lightCount = (int)clamp(g_MaterialParams.w, 0.0, 4.0);

    float3 F0 = lerp(float3(0.04, 0.04, 0.04), albedo, metallic);
    float3 direct = float3(0.0, 0.0, 0.0);

    [loop]
    for (int i = 0; i < lightCount; ++i) {
        float3 L = float3(0.0, 0.0, 1.0);
        float attenuation = 1.0;
        float lightType = g_Lights[i].PosAndType.w;

        if (lightType < 0.5) {
            L = normalize(g_Lights[i].DirAndRange.xyz);
        } else {
            float3 toLight = g_Lights[i].PosAndType.xyz - PSIn.WorldPos;
            float dist = length(toLight);
            L = toLight / max(dist, 0.0001);

            float range = max(g_Lights[i].DirAndRange.w, 0.01);
            float window = saturate(1.0 - dist / range);
            attenuation = (window * window) / (dist * dist + 1.0);

            if (lightType > 1.5) {
                float3 spotDir = normalize(g_Lights[i].DirAndRange.xyz);
                attenuation *= saturate((dot(-L, spotDir) - 0.75) * 5.0);
            }
        }

        float NdotL = saturate(dot(N, L));
        if (NdotL <= 0.0) {
            continue;
        }

        float3 H = normalize(L + V);
        float NdotV = max(dot(N, V), 0.0001);
        float NdotH = saturate(dot(N, H));
        float VdotH = saturate(dot(V, H));

        float D = DistributionGGX(NdotH, roughness);
        float G = GeometrySchlickGGX(NdotV, roughness) * GeometrySchlickGGX(NdotL, roughness);
        float3 F = FresnelSchlick(F0, VdotH);
        float3 specular = (D * G * F) / max(4.0 * NdotV * NdotL, 0.0001);
        float3 kd = (1.0 - F) * (1.0 - metallic);

        float3 radiance = g_Lights[i].ColorAndIntensity.rgb * g_Lights[i].ColorAndIntensity.w;
        direct += (kd * albedo / PI + specular) * radiance * NdotL * attenuation;
    }

    float hemi = saturate(N.z * 0.5 + 0.5);
    float3 ambient = lerp(float3(0.055, 0.065, 0.09), float3(0.16, 0.21, 0.30), hemi) * albedo;
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.22;
    float3 lit = direct + ambient + rim * float3(0.18, 0.54, 0.96);

    PSOut.Color = float4(unlit ? albedo : lit, PSIn.Color.a);
}
)";

        constexpr const char* kSkyVS = R"(
struct PSInput {
    float4 Pos : SV_POSITION;
    float2 NDC : TEXCOORD0;
};

void main(in uint VertId : SV_VertexID, out PSInput PSIn) {
    float2 pos = float2((VertId == 1) ? 3.0 : -1.0, (VertId == 2) ? 3.0 : -1.0);
    PSIn.Pos = float4(pos, 1.0, 1.0);
    PSIn.NDC = pos;
}
)";

        constexpr const char* kSkyPS = R"(
cbuffer SkyConstants {
    float4x4 g_InvViewProj;
    float4   g_SunDir;
    float4   g_SkyTint;
};

struct PSInput {
    float4 Pos : SV_POSITION;
    float2 NDC : TEXCOORD0;
};

struct PSOutput {
    float4 Color : SV_TARGET;
};

void main(in PSInput PSIn, out PSOutput PSOut) {
    float4 nearP = mul(float4(PSIn.NDC, 0.0, 1.0), g_InvViewProj);
    float4 farP  = mul(float4(PSIn.NDC, 1.0, 1.0), g_InvViewProj);
    float3 dir   = normalize((farP.xyz / farP.w) - (nearP.xyz / nearP.w));

    float up = clamp(dir.z, -1.0, 1.0);
    float3 zenith  = lerp(float3(0.08, 0.22, 0.48), g_SkyTint.rgb * 1.4, 0.35);
    float3 horizon = float3(0.46, 0.58, 0.72);
    float3 ground  = float3(0.10, 0.11, 0.13);

    float3 col = (up >= 0.0)
        ? lerp(horizon, zenith, pow(max(up, 0.0), 0.55))
        : lerp(horizon * 0.55, ground, pow(max(-up, 0.0), 0.45));

    float sunDot = max(dot(dir, normalize(g_SunDir.xyz)), 0.0);
    col += float3(1.0, 0.90, 0.72) * (pow(sunDot, 196.0) * 1.5 + pow(sunDot, 12.0) * 0.18);
    PSOut.Color = float4(col, 1.0);
}
)";

        constexpr const char* kGridVS = R"(
cbuffer GridConstants {
    float4x4 g_ViewProj;
    float4   g_CameraPos;
};

struct VSInput {
    float3 Pos : ATTRIB0;
};

struct PSInput {
    float4 Pos      : SV_POSITION;
    float3 WorldPos : TEXCOORD0;
};

void main(in VSInput VSIn, out PSInput PSIn) {
    PSIn.WorldPos = VSIn.Pos;
    PSIn.Pos      = mul(float4(VSIn.Pos, 1.0), g_ViewProj);
}
)";

        constexpr const char* kGridPS = R"(
cbuffer GridConstants {
    float4x4 g_ViewProj;
    float4   g_CameraPos;
};

struct PSInput {
    float4 Pos      : SV_POSITION;
    float3 WorldPos : TEXCOORD0;
};

struct PSOutput {
    float4 Color : SV_TARGET;
};

float GridFactor(float2 coord, float scale) {
    float2 p = coord * scale;
    float2 grid = abs(frac(p - 0.5) - 0.5) / fwidth(p);
    float lineVal = min(grid.x, grid.y);
    return 1.0 - min(lineVal, 1.0);
}

void main(in PSInput PSIn, out PSOutput PSOut) {
    float2 xy = PSIn.WorldPos.xy;
    float minorGrid = GridFactor(xy, 1.0);
    float majorGrid = GridFactor(xy, 0.2);

    float dist = length(xy - g_CameraPos.xy);
    float fade = saturate(1.0 - dist / 45.0);

    float3 col = float3(0.18, 0.20, 0.25) * minorGrid * 0.45
               + float3(0.28, 0.32, 0.40) * majorGrid * 0.85;

    // Subtle X (red) and Y (green) axis lines on the Z=0 ground plane
    float axisX = 1.0 - min(abs(xy.y) / max(fwidth(xy.y) * 1.5, 0.001), 1.0);
    float axisY = 1.0 - min(abs(xy.x) / max(fwidth(xy.x) * 1.5, 0.001), 1.0);
    col = lerp(col, float3(0.75, 0.22, 0.22), axisX * 0.7);
    col = lerp(col, float3(0.24, 0.72, 0.32), axisY * 0.7);

    float alpha = max(max(minorGrid * 0.35, majorGrid * 0.65), max(axisX, axisY) * 0.8) * fade;
    PSOut.Color = float4(col, alpha);
}
)";

        struct DebugLineConstants {
            glm::mat4 viewProj;
        };

        constexpr const char* kDebugLineVS = R"(
cbuffer DebugLineConstants {
    float4x4 g_ViewProj;
};

struct VSInput {
    float3 Pos   : ATTRIB0;
    float4 Color : ATTRIB1;
};

struct PSInput {
    float4 Pos   : SV_POSITION;
    float4 Color : COLOR0;
};

void main(in VSInput VSIn, out PSInput PSIn) {
    PSIn.Pos   = mul(float4(VSIn.Pos, 1.0), g_ViewProj);
    PSIn.Color = VSIn.Color;
}
)";

        constexpr const char* kDebugLinePS = R"(
struct PSInput {
    float4 Pos   : SV_POSITION;
    float4 Color : COLOR0;
};

struct PSOutput {
    float4 Color : SV_TARGET;
};

void main(in PSInput PSIn, out PSOutput PSOut) {
    if (PSIn.Color.a <= 0.001) {
        discard;
    }
    PSOut.Color = PSIn.Color;
}
)";
    }

    DiligentRenderer::~DiligentRenderer() {
        Shutdown();
    }

    Result<void> DiligentRenderer::Initialize(const RenderInitParams& params) {
        if (!params.nativeWindowHandle) {
            return std::unexpected(Error{"DiligentRenderer::Initialize received null nativeWindowHandle"});
        }

        m_VSync = params.vsync;
        m_ViewportWidth = params.width > 0 ? params.width : 1280;
        m_ViewportHeight = params.height > 0 ? params.height : 720;

        Diligent::SwapChainDesc swapChainDesc;
        swapChainDesc.Width = params.width;
        swapChainDesc.Height = params.height;

        bool initialized = false;

#if defined(_WIN32)
        if (auto* factoryD3D12 = Diligent::GetEngineFactoryD3D12()) {
            Diligent::EngineD3D12CreateInfo engineCI;
            factoryD3D12->CreateDeviceAndContextsD3D12(engineCI, &m_Device, &m_ImmediateContext);
            if (m_Device && m_ImmediateContext) {
                Diligent::Win32NativeWindow window{params.nativeWindowHandle};
                factoryD3D12->CreateSwapChainD3D12(m_Device, m_ImmediateContext, swapChainDesc, Diligent::FullScreenModeDesc{}, window, &m_SwapChain);
                if (m_SwapChain) {
                    RV_CORE_INFO("DiligentRenderer initialized using D3D12 backend (GPU: {})", m_Device->GetAdapterInfo().Description);
                    initialized = true;
                }
            }
        }
#endif

#if defined(VULKAN_SUPPORTED) && VULKAN_SUPPORTED
        if (!initialized) {
            if (auto* factoryVk = Diligent::GetEngineFactoryVk()) {
                Diligent::EngineVkCreateInfo engineCI;
                factoryVk->CreateDeviceAndContextsVk(engineCI, &m_Device, &m_ImmediateContext);
                if (m_Device && m_ImmediateContext) {
#if defined(_WIN32)
                    Diligent::Win32NativeWindow window{params.nativeWindowHandle};
                    factoryVk->CreateSwapChainVk(m_Device, m_ImmediateContext, swapChainDesc, window, &m_SwapChain);
#endif
                    if (m_SwapChain) {
                        RV_CORE_INFO("DiligentRenderer initialized using Vulkan backend (GPU: {})", m_Device->GetAdapterInfo().Description);
                        initialized = true;
                    }
                }
            }
        }
#endif

        if (!initialized) {
            return std::unexpected(Error{"Failed to initialize DiligentEngine device or swap chain"});
        }

        CreateMeshPipeline();
        CreateSkyPipeline();
        CreateGridPipeline();
        CreateDebugLinePipeline();
        CreateSceneBuffers();
        CreateViewportTargets(m_ViewportWidth, m_ViewportHeight);
        m_AssetImporter = params.assetImporter;
        RV_CORE_INFO("Scene-driven renderer & mesh presets ready ({}x{})", m_ViewportWidth, m_ViewportHeight);

        return {};
    }

    void DiligentRenderer::CreateMeshPipeline() {
        Diligent::GraphicsPipelineStateCreateInfo psoCI;
        psoCI.PSODesc.Name = "Rvelent Lit Mesh PSO";
        psoCI.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;

        psoCI.GraphicsPipeline.NumRenderTargets = 1;
        psoCI.GraphicsPipeline.RTVFormats[0] = Diligent::TEX_FORMAT_RGBA8_UNORM;
        psoCI.GraphicsPipeline.DSVFormat = Diligent::TEX_FORMAT_D32_FLOAT;
        psoCI.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        psoCI.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_BACK;
        psoCI.GraphicsPipeline.RasterizerDesc.FrontCounterClockwise = true;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthEnable = true;

        Diligent::ShaderCreateInfo shaderCI;
        shaderCI.SourceLanguage = Diligent::SHADER_SOURCE_LANGUAGE_HLSL;
        shaderCI.Desc.UseCombinedTextureSamplers = true;

        Diligent::RefCntAutoPtr<Diligent::IShader> vs;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_VERTEX;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Lit Mesh VS";
        shaderCI.Source = kMeshVS;
        m_Device->CreateShader(shaderCI, &vs);

        Diligent::RefCntAutoPtr<Diligent::IShader> ps;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_PIXEL;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Lit Mesh PS";
        shaderCI.Source = kMeshPS;
        m_Device->CreateShader(shaderCI, &ps);

        Diligent::BufferDesc cbDesc;
        cbDesc.Name = "Mesh Constants CB";
        cbDesc.Size = sizeof(MeshConstants);
        cbDesc.Usage = Diligent::USAGE_DYNAMIC;
        cbDesc.BindFlags = Diligent::BIND_UNIFORM_BUFFER;
        cbDesc.CPUAccessFlags = Diligent::CPU_ACCESS_WRITE;
        m_Device->CreateBuffer(cbDesc, nullptr, &m_MeshCB);

        Diligent::LayoutElement layoutElems[] = {
            Diligent::LayoutElement{0, 0, 3, Diligent::VT_FLOAT32, false},
            Diligent::LayoutElement{1, 0, 3, Diligent::VT_FLOAT32, false},
            Diligent::LayoutElement{2, 0, 4, Diligent::VT_FLOAT32, false}
        };
        psoCI.GraphicsPipeline.InputLayout.LayoutElements = layoutElems;
        psoCI.GraphicsPipeline.InputLayout.NumElements = _countof(layoutElems);

        psoCI.pVS = vs;
        psoCI.pPS = ps;
        psoCI.PSODesc.ResourceLayout.DefaultVariableType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;

        m_Device->CreateGraphicsPipelineState(psoCI, &m_MeshPSO);
        if (m_MeshPSO) {
            m_MeshPSO->GetStaticVariableByName(Diligent::SHADER_TYPE_VERTEX, "Constants")->Set(m_MeshCB);
            m_MeshPSO->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "Constants")->Set(m_MeshCB);
            m_MeshPSO->CreateShaderResourceBinding(&m_MeshSRB, true);
        }

        psoCI.PSODesc.Name = "Rvelent Wireframe Mesh PSO";
        psoCI.GraphicsPipeline.RasterizerDesc.FillMode = Diligent::FILL_MODE_WIREFRAME;
        psoCI.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
        m_Device->CreateGraphicsPipelineState(psoCI, &m_MeshWireframePSO);
        if (m_MeshWireframePSO) {
            m_MeshWireframePSO->GetStaticVariableByName(Diligent::SHADER_TYPE_VERTEX, "Constants")->Set(m_MeshCB);
            m_MeshWireframePSO->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "Constants")->Set(m_MeshCB);
            m_MeshWireframePSO->CreateShaderResourceBinding(&m_MeshWireframeSRB, true);
        }
        if (!m_MeshPSO || !m_MeshWireframePSO) {
            RV_CORE_ERROR("Failed to create the PBR mesh pipeline state (check HLSL compilation)");
        }
    }

    void DiligentRenderer::CreateSkyPipeline() {
        Diligent::GraphicsPipelineStateCreateInfo psoCI;
        psoCI.PSODesc.Name = "Rvelent Atmospheric Sky PSO";
        psoCI.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;

        psoCI.GraphicsPipeline.NumRenderTargets = 1;
        psoCI.GraphicsPipeline.RTVFormats[0] = Diligent::TEX_FORMAT_RGBA8_UNORM;
        psoCI.GraphicsPipeline.DSVFormat = Diligent::TEX_FORMAT_D32_FLOAT;
        psoCI.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        psoCI.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthEnable = false;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = false;

        Diligent::ShaderCreateInfo shaderCI;
        shaderCI.SourceLanguage = Diligent::SHADER_SOURCE_LANGUAGE_HLSL;
        shaderCI.Desc.UseCombinedTextureSamplers = true;

        Diligent::RefCntAutoPtr<Diligent::IShader> vs;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_VERTEX;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Sky VS";
        shaderCI.Source = kSkyVS;
        m_Device->CreateShader(shaderCI, &vs);

        Diligent::RefCntAutoPtr<Diligent::IShader> ps;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_PIXEL;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Sky PS";
        shaderCI.Source = kSkyPS;
        m_Device->CreateShader(shaderCI, &ps);

        Diligent::BufferDesc cbDesc;
        cbDesc.Name = "Sky Constants CB";
        cbDesc.Size = sizeof(SkyConstants);
        cbDesc.Usage = Diligent::USAGE_DYNAMIC;
        cbDesc.BindFlags = Diligent::BIND_UNIFORM_BUFFER;
        cbDesc.CPUAccessFlags = Diligent::CPU_ACCESS_WRITE;
        m_Device->CreateBuffer(cbDesc, nullptr, &m_SkyCB);

        psoCI.pVS = vs;
        psoCI.pPS = ps;
        psoCI.PSODesc.ResourceLayout.DefaultVariableType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;

        m_Device->CreateGraphicsPipelineState(psoCI, &m_SkyPSO);
        if (m_SkyPSO) {
            m_SkyPSO->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "SkyConstants")->Set(m_SkyCB);
            m_SkyPSO->CreateShaderResourceBinding(&m_SkySRB, true);
        }
    }

    void DiligentRenderer::CreateGridPipeline() {
        Diligent::GraphicsPipelineStateCreateInfo psoCI;
        psoCI.PSODesc.Name = "Rvelent Ground Grid PSO";
        psoCI.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;

        psoCI.GraphicsPipeline.NumRenderTargets = 1;
        psoCI.GraphicsPipeline.RTVFormats[0] = Diligent::TEX_FORMAT_RGBA8_UNORM;
        psoCI.GraphicsPipeline.DSVFormat = Diligent::TEX_FORMAT_D32_FLOAT;
        psoCI.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        psoCI.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthEnable = true;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = false;

        auto& rt0 = psoCI.GraphicsPipeline.BlendDesc.RenderTargets[0];
        rt0.BlendEnable = true;
        rt0.SrcBlend = Diligent::BLEND_FACTOR_SRC_ALPHA;
        rt0.DestBlend = Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
        rt0.BlendOp = Diligent::BLEND_OPERATION_ADD;
        rt0.SrcBlendAlpha = Diligent::BLEND_FACTOR_ONE;
        rt0.DestBlendAlpha = Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
        rt0.BlendOpAlpha = Diligent::BLEND_OPERATION_ADD;

        Diligent::ShaderCreateInfo shaderCI;
        shaderCI.SourceLanguage = Diligent::SHADER_SOURCE_LANGUAGE_HLSL;
        shaderCI.Desc.UseCombinedTextureSamplers = true;

        Diligent::RefCntAutoPtr<Diligent::IShader> vs;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_VERTEX;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Grid VS";
        shaderCI.Source = kGridVS;
        m_Device->CreateShader(shaderCI, &vs);

        Diligent::RefCntAutoPtr<Diligent::IShader> ps;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_PIXEL;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Grid PS";
        shaderCI.Source = kGridPS;
        m_Device->CreateShader(shaderCI, &ps);

        Diligent::BufferDesc cbDesc;
        cbDesc.Name = "Grid Constants CB";
        cbDesc.Size = sizeof(GridConstants);
        cbDesc.Usage = Diligent::USAGE_DYNAMIC;
        cbDesc.BindFlags = Diligent::BIND_UNIFORM_BUFFER;
        cbDesc.CPUAccessFlags = Diligent::CPU_ACCESS_WRITE;
        m_Device->CreateBuffer(cbDesc, nullptr, &m_GridCB);

        Diligent::LayoutElement layoutElems[] = {
            Diligent::LayoutElement{0, 0, 3, Diligent::VT_FLOAT32, false}
        };
        psoCI.GraphicsPipeline.InputLayout.LayoutElements = layoutElems;
        psoCI.GraphicsPipeline.InputLayout.NumElements = _countof(layoutElems);

        psoCI.pVS = vs;
        psoCI.pPS = ps;
        psoCI.PSODesc.ResourceLayout.DefaultVariableType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;

        m_Device->CreateGraphicsPipelineState(psoCI, &m_GridPSO);
        if (m_GridPSO) {
            m_GridPSO->GetStaticVariableByName(Diligent::SHADER_TYPE_VERTEX, "GridConstants")->Set(m_GridCB);
            m_GridPSO->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "GridConstants")->Set(m_GridCB);
            m_GridPSO->CreateShaderResourceBinding(&m_GridSRB, true);
        }
    }

    void DiligentRenderer::CreateDebugLinePipeline() {
        Diligent::GraphicsPipelineStateCreateInfo psoCI;
        psoCI.PSODesc.Name = "Rvelent Debug Line PSO";
        psoCI.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;

        psoCI.GraphicsPipeline.NumRenderTargets = 1;
        psoCI.GraphicsPipeline.RTVFormats[0] = Diligent::TEX_FORMAT_RGBA8_UNORM;
        psoCI.GraphicsPipeline.DSVFormat = Diligent::TEX_FORMAT_D32_FLOAT;
        psoCI.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_LINE_LIST;
        psoCI.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthEnable = true;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = false;
        psoCI.GraphicsPipeline.DepthStencilDesc.DepthFunc = Diligent::COMPARISON_FUNC_LESS_EQUAL;

        auto& rt0 = psoCI.GraphicsPipeline.BlendDesc.RenderTargets[0];
        rt0.BlendEnable = true;
        rt0.SrcBlend = Diligent::BLEND_FACTOR_SRC_ALPHA;
        rt0.DestBlend = Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
        rt0.BlendOp = Diligent::BLEND_OPERATION_ADD;
        rt0.SrcBlendAlpha = Diligent::BLEND_FACTOR_ONE;
        rt0.DestBlendAlpha = Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
        rt0.BlendOpAlpha = Diligent::BLEND_OPERATION_ADD;

        Diligent::ShaderCreateInfo shaderCI;
        shaderCI.SourceLanguage = Diligent::SHADER_SOURCE_LANGUAGE_HLSL;
        shaderCI.Desc.UseCombinedTextureSamplers = true;

        Diligent::RefCntAutoPtr<Diligent::IShader> vs;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_VERTEX;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Debug Line VS";
        shaderCI.Source = kDebugLineVS;
        m_Device->CreateShader(shaderCI, &vs);

        Diligent::RefCntAutoPtr<Diligent::IShader> ps;
        shaderCI.Desc.ShaderType = Diligent::SHADER_TYPE_PIXEL;
        shaderCI.EntryPoint = "main";
        shaderCI.Desc.Name = "Debug Line PS";
        shaderCI.Source = kDebugLinePS;
        m_Device->CreateShader(shaderCI, &ps);

        Diligent::BufferDesc cbDesc;
        cbDesc.Name = "Debug Line Constants CB";
        cbDesc.Size = sizeof(DebugLineConstants);
        cbDesc.Usage = Diligent::USAGE_DYNAMIC;
        cbDesc.BindFlags = Diligent::BIND_UNIFORM_BUFFER;
        cbDesc.CPUAccessFlags = Diligent::CPU_ACCESS_WRITE;
        m_Device->CreateBuffer(cbDesc, nullptr, &m_DebugLineCB);

        Diligent::LayoutElement layoutElems[] = {
            Diligent::LayoutElement{0, 0, 3, Diligent::VT_FLOAT32, false},
            Diligent::LayoutElement{1, 0, 4, Diligent::VT_FLOAT32, false}
        };
        psoCI.GraphicsPipeline.InputLayout.LayoutElements = layoutElems;
        psoCI.GraphicsPipeline.InputLayout.NumElements = _countof(layoutElems);

        psoCI.pVS = vs;
        psoCI.pPS = ps;
        psoCI.PSODesc.ResourceLayout.DefaultVariableType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;

        m_Device->CreateGraphicsPipelineState(psoCI, &m_DebugLinePSO);
        if (m_DebugLinePSO) {
            m_DebugLinePSO->GetStaticVariableByName(Diligent::SHADER_TYPE_VERTEX, "DebugLineConstants")->Set(m_DebugLineCB);
            m_DebugLinePSO->CreateShaderResourceBinding(&m_DebugLineSRB, true);
            RV_CORE_INFO("3D debug line pass ready (line-list PSO)");
        } else {
            RV_CORE_ERROR("Failed to create the debug line pipeline state (check HLSL compilation)");
        }
    }

    DiligentRenderer::GPUMesh DiligentRenderer::UploadMeshData(const MeshData& data) {
        GPUMesh gpu;
        if (!m_Device || data.vertices.empty() || data.indices.empty()) {
            return gpu;
        }
        gpu.indexCount = static_cast<uint32_t>(data.indices.size());

        Diligent::BufferDesc vbDesc;
        vbDesc.Name = "Mesh VB";
        vbDesc.Usage = Diligent::USAGE_IMMUTABLE;
        vbDesc.BindFlags = Diligent::BIND_VERTEX_BUFFER;
        vbDesc.Size = static_cast<Diligent::Uint64>(data.vertices.size() * sizeof(Vertex));
        Diligent::BufferData vbData{data.vertices.data(), vbDesc.Size};
        m_Device->CreateBuffer(vbDesc, &vbData, &gpu.vertexBuffer);

        Diligent::BufferDesc ibDesc;
        ibDesc.Name = "Mesh IB";
        ibDesc.Usage = Diligent::USAGE_IMMUTABLE;
        ibDesc.BindFlags = Diligent::BIND_INDEX_BUFFER;
        ibDesc.Size = static_cast<Diligent::Uint64>(data.indices.size() * sizeof(uint32_t));
        Diligent::BufferData ibData{data.indices.data(), ibDesc.Size};
        m_Device->CreateBuffer(ibDesc, &ibData, &gpu.indexBuffer);
        return gpu;
    }

    const DiligentRenderer::GPUMesh* DiligentRenderer::ResolveImportedMesh(const std::string& virtualPath) {
        if (virtualPath.empty()) {
            return nullptr;
        }

        const auto physical = VFS::Resolve(virtualPath);
        std::string lowerExt = physical.extension().string();
        std::transform(lowerExt.begin(), lowerExt.end(), lowerExt.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });

        // Engine primitive mesh descriptors (.rmesh)
        if (lowerExt == ".rmesh") {
            std::string primName = physical.stem().string();
            if (std::ifstream in(physical); in) {
                std::ostringstream ss;
                ss << in.rdbuf();
                const std::string txt = ss.str();
                if (txt.find("Sphere") != std::string::npos) primName = "Sphere";
                else if (txt.find("Torus") != std::string::npos) primName = "Torus";
                else if (txt.find("Cone") != std::string::npos) primName = "Cone";
                else if (txt.find("Plane") != std::string::npos) primName = "Plane";
                else if (txt.find("Cube") != std::string::npos) primName = "Cube";
            }
            size_t idx = 0;
            if (primName == "Sphere") idx = 1;
            else if (primName == "Torus") idx = 2;
            else if (primName == "Cone") idx = 3;
            else if (primName == "Plane") idx = 4;
            return m_PresetMeshes[idx].indexCount > 0 ? &m_PresetMeshes[idx] : nullptr;
        }

        std::error_code ec;
        if (!std::filesystem::exists(physical, ec)) {
            if (const auto it = m_ImportedMeshCache.find(virtualPath); it == m_ImportedMeshCache.end() || !it->second.failed) {
                RV_CORE_WARN("Mesh asset not found: {}", virtualPath);
                GPUMesh missing;
                missing.failed = true;
                m_ImportedMeshCache.insert_or_assign(virtualPath, std::move(missing));
            }
            return nullptr;
        }
        const auto mtime = std::filesystem::last_write_time(physical, ec);
        if (const auto it = m_ImportedMeshCache.find(virtualPath); it != m_ImportedMeshCache.end()) {
            if (it->second.lastWriteTime == mtime) {
                return (it->second.failed || it->second.indexCount == 0) ? nullptr : &it->second;
            }
        }

        if (m_AssetImporter && m_AssetImporter->CanImport(physical)) {
            if (auto res = m_AssetImporter->ImportMeshes(physical); res && !res->empty()) {
                GPUMesh uploaded = UploadMeshData((*res)[0].mesh);
                uploaded.lastWriteTime = mtime;
                uploaded.failed = (uploaded.indexCount == 0);
                auto [it, _] = m_ImportedMeshCache.insert_or_assign(virtualPath, std::move(uploaded));
                return (!it->second.failed && it->second.indexCount > 0) ? &it->second : nullptr;
            } else if (!res) {
                RV_CORE_WARN("Asset mesh import failed ({}): {}", virtualPath, res.error().message);
            }
        }
        GPUMesh failedEntry;
        failedEntry.failed = true;
        failedEntry.lastWriteTime = mtime;
        m_ImportedMeshCache.insert_or_assign(virtualPath, std::move(failedEntry));
        return nullptr;
    }

    void DiligentRenderer::CreateSceneBuffers() {
        // Upload GPU buffers for all MeshPreset primitives
        constexpr MeshPreset presets[] = {
            MeshPreset::Cube, MeshPreset::Sphere, MeshPreset::Torus, MeshPreset::Cone, MeshPreset::Plane
        };
        for (size_t i = 0; i < m_PresetMeshes.size(); ++i) {
            m_PresetMeshes[i] = UploadMeshData(MeshGenerator::CreatePreset(presets[i]));
        }

        // Ground Grid Quad on XY plane (Z = 0)
        constexpr float ext = 60.0f;
        constexpr GridVertex gridVerts[] = {
            {{-ext, -ext, 0.0f}}, {{+ext, -ext, 0.0f}},
            {{+ext, +ext, 0.0f}}, {{-ext, +ext, 0.0f}},
        };
        constexpr uint32_t gridIndices[] = {0, 1, 2, 0, 2, 3};

        Diligent::BufferDesc gvbDesc;
        gvbDesc.Name = "Grid VB";
        gvbDesc.Usage = Diligent::USAGE_IMMUTABLE;
        gvbDesc.BindFlags = Diligent::BIND_VERTEX_BUFFER;
        gvbDesc.Size = sizeof(gridVerts);
        Diligent::BufferData gvbData{gridVerts, sizeof(gridVerts)};
        m_Device->CreateBuffer(gvbDesc, &gvbData, &m_GridVB);

        Diligent::BufferDesc gibDesc;
        gibDesc.Name = "Grid IB";
        gibDesc.Usage = Diligent::USAGE_IMMUTABLE;
        gibDesc.BindFlags = Diligent::BIND_INDEX_BUFFER;
        gibDesc.Size = sizeof(gridIndices);
        Diligent::BufferData gibData{gridIndices, sizeof(gridIndices)};
        m_Device->CreateBuffer(gibDesc, &gibData, &m_GridIB);
    }

    void DiligentRenderer::CreateViewportTargets(uint32_t width, uint32_t height) {
        m_ViewportColorTex.Release();
        m_ViewportRTV.Release();
        m_ViewportSRV.Release();
        m_ViewportDepthTex.Release();
        m_ViewportDSV.Release();

        Diligent::TextureDesc colorDesc;
        colorDesc.Name = "Viewport Color Target";
        colorDesc.Type = Diligent::RESOURCE_DIM_TEX_2D;
        colorDesc.Width = width;
        colorDesc.Height = height;
        colorDesc.Format = Diligent::TEX_FORMAT_RGBA8_UNORM;
        colorDesc.BindFlags = Diligent::BIND_RENDER_TARGET | Diligent::BIND_SHADER_RESOURCE;
        m_Device->CreateTexture(colorDesc, nullptr, &m_ViewportColorTex);
        if (m_ViewportColorTex) {
            m_ViewportRTV = m_ViewportColorTex->GetDefaultView(Diligent::TEXTURE_VIEW_RENDER_TARGET);
            m_ViewportSRV = m_ViewportColorTex->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE);
        }

        Diligent::TextureDesc depthDesc;
        depthDesc.Name = "Viewport Depth Target";
        depthDesc.Type = Diligent::RESOURCE_DIM_TEX_2D;
        depthDesc.Width = width;
        depthDesc.Height = height;
        depthDesc.Format = Diligent::TEX_FORMAT_D32_FLOAT;
        depthDesc.BindFlags = Diligent::BIND_DEPTH_STENCIL;
        m_Device->CreateTexture(depthDesc, nullptr, &m_ViewportDepthTex);
        if (m_ViewportDepthTex) {
            m_ViewportDSV = m_ViewportDepthTex->GetDefaultView(Diligent::TEXTURE_VIEW_DEPTH_STENCIL);
        }
    }

    void DiligentRenderer::EnsureDebugLineBuffer(size_t vertexCount) {
        if (!m_Device || vertexCount == 0) {
            return;
        }
        if (m_DebugLineVB && vertexCount <= m_DebugLineCapacity) {
            return;
        }

        size_t capacity = std::max<size_t>(1024, m_DebugLineCapacity * 2);
        while (capacity < vertexCount) {
            capacity *= 2;
        }

        m_DebugLineVB.Release();
        Diligent::BufferDesc desc;
        desc.Name = "Debug Line VB";
        desc.Usage = Diligent::USAGE_DYNAMIC;
        desc.BindFlags = Diligent::BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = Diligent::CPU_ACCESS_WRITE;
        desc.Size = static_cast<Diligent::Uint64>(capacity * sizeof(DebugLineVertex));
        m_Device->CreateBuffer(desc, nullptr, &m_DebugLineVB);
        m_DebugLineCapacity = m_DebugLineVB ? capacity : 0;
    }

    void DiligentRenderer::DrawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color) {
        m_DebugLineVertices.push_back({start, color});
        m_DebugLineVertices.push_back({end, color});
    }

    void DiligentRenderer::DrawBox(const glm::vec3& center, const glm::vec3& halfExtents, const glm::vec4& color,
                                   const glm::mat4& worldTransform) {
        const glm::vec3 localCorners[8] = {
            {-1.0f, -1.0f, -1.0f}, {+1.0f, -1.0f, -1.0f}, {+1.0f, +1.0f, -1.0f}, {-1.0f, +1.0f, -1.0f},
            {-1.0f, -1.0f, +1.0f}, {+1.0f, -1.0f, +1.0f}, {+1.0f, +1.0f, +1.0f}, {-1.0f, +1.0f, +1.0f}
        };
        glm::vec3 corners[8];
        for (size_t i = 0; i < 8; ++i) {
            const glm::vec4 world = worldTransform * glm::vec4(center + localCorners[i] * halfExtents, 1.0f);
            corners[i] = glm::vec3(world);
        }

        static constexpr int kEdges[12][2] = {
            {0, 1}, {1, 2}, {2, 3}, {3, 0},
            {4, 5}, {5, 6}, {6, 7}, {7, 4},
            {0, 4}, {1, 5}, {2, 6}, {3, 7}
        };
        for (const auto& edge : kEdges) {
            DrawLine(corners[edge[0]], corners[edge[1]], color);
        }
    }

    void DiligentRenderer::DrawWireSphere(const glm::vec3& center, float radius, const glm::vec4& color, int segments) {
        segments = std::max(segments, 3);
        const float step = glm::two_pi<float>() / static_cast<float>(segments);
        const glm::vec3 axes[3][2] = {
            {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
            {{0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}},
            {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}
        };

        for (const auto& plane : axes) {
            glm::vec3 previous = center + plane[0] * radius;
            for (int i = 1; i <= segments; ++i) {
                const float angle = step * static_cast<float>(i);
                const glm::vec3 point = center + (plane[0] * std::cos(angle) + plane[1] * std::sin(angle)) * radius;
                DrawLine(previous, point, color);
                previous = point;
            }
        }
    }

    void DiligentRenderer::RegisterCustomPass(std::string_view passId, CustomPassCallback callback) {
        if (passId.empty() || !callback) {
            return;
        }
        const auto it = std::find_if(m_CustomPasses.begin(), m_CustomPasses.end(), [passId](const CustomPass& pass) {
            return pass.id == passId;
        });
        if (it != m_CustomPasses.end()) {
            it->callback = std::move(callback);
            return;
        }
        m_CustomPasses.push_back(CustomPass{std::string(passId), std::move(callback)});
    }

    void DiligentRenderer::UnregisterCustomPass(std::string_view passId) {
        std::erase_if(m_CustomPasses, [passId](const CustomPass& pass) {
            return pass.id == passId;
        });
    }

    void DiligentRenderer::Shutdown() {
        if (m_ImmediateContext) {
            m_ImmediateContext->Flush();
        }
        m_CustomPasses.clear();
        m_DebugLineVertices.clear();
        m_DebugLineCapacity = 0;
        m_DebugLineVB.Release();
        m_DebugLineSRB.Release();
        m_DebugLineCB.Release();
        m_DebugLinePSO.Release();

        m_ViewportDSV.Release();
        m_ViewportDepthTex.Release();
        m_ViewportSRV.Release();
        m_ViewportRTV.Release();
        m_ViewportColorTex.Release();

        m_SkyCB.Release();
        m_SkySRB.Release();
        m_SkyPSO.Release();

        m_GridCB.Release();
        m_GridIB.Release();
        m_GridVB.Release();
        m_GridSRB.Release();
        m_GridPSO.Release();

        for (auto& gpu : m_PresetMeshes) {
            gpu.vertexBuffer.Release();
            gpu.indexBuffer.Release();
            gpu.indexCount = 0;
        }
        m_ImportedMeshCache.clear();
        m_AssetImporter = nullptr;
        m_MeshCB.Release();
        m_MeshSRB.Release();
        m_MeshWireframeSRB.Release();
        m_MeshWireframePSO.Release();
        m_MeshPSO.Release();

        m_SwapChain.Release();
        m_ImmediateContext.Release();
        m_Device.Release();
    }

    void DiligentRenderer::BeginFrame() {
        if (!m_ImmediateContext || !m_SwapChain) {
            return;
        }

        auto* pRTV = m_SwapChain->GetCurrentBackBufferRTV();
        auto* pDSV = m_SwapChain->GetDepthBufferDSV();

        m_ImmediateContext->SetRenderTargets(1, &pRTV, pDSV, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

        const float clearColor[4] = {0.08f, 0.082f, 0.09f, 1.0f};
        m_ImmediateContext->ClearRenderTarget(pRTV, clearColor, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
        if (pDSV) {
            m_ImmediateContext->ClearDepthStencil(pDSV, Diligent::CLEAR_DEPTH_FLAG, 1.0f, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
        }
    }

    void DiligentRenderer::RenderScene(const RenderSceneView& sceneView) {
        if (!m_ImmediateContext || !m_ViewportRTV || !m_MeshPSO) {
            return;
        }

        auto* rtv = m_ViewportRTV.RawPtr();
        auto* dsv = m_ViewportDSV.RawPtr();
        m_ImmediateContext->SetRenderTargets(1, &rtv, dsv, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

        const glm::vec3 skyTint = sceneView.skyClearColor;
        const float vpClear[4] = {skyTint.r, skyTint.g, skyTint.b, 1.0f};
        m_ImmediateContext->ClearRenderTarget(rtv, vpClear, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
        if (dsv) {
            m_ImmediateContext->ClearDepthStencil(dsv, Diligent::CLEAR_DEPTH_FLAG, 1.0f, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
        }

        const RenderCameraData cam = sceneView.hasCamera ? sceneView.camera : RenderCameraData{};
        const glm::vec3 camPos = cam.position;
        const glm::vec3 camRot = cam.rotationEuler;
        const float fovDeg = cam.fovDegrees;
        const float nearClip = cam.nearClip;
        const float farClip = cam.farClip;

        // Right-Handed Z-Up forward vector (X=Pitch, Z=Yaw)
        const float pitchRad = glm::radians(camRot.x);
        const float yawRad = glm::radians(camRot.z);
        const glm::vec3 camForward = glm::normalize(glm::vec3{
            std::cos(pitchRad) * std::cos(yawRad),
            std::cos(pitchRad) * std::sin(yawRad),
            std::sin(pitchRad)
        });

        const float aspect = static_cast<float>(m_ViewportWidth) / static_cast<float>(m_ViewportHeight > 0 ? m_ViewportHeight : 1);
        const glm::mat4 view = glm::lookAt(camPos, camPos + camForward, glm::vec3(0.0f, 0.0f, 1.0f));
        glm::mat4 proj(1.0f);
        if (m_Orthographic) {
            const float halfH = std::max(1.5f, glm::length(camPos) * 0.45f);
            const float halfW = halfH * aspect;
            proj = glm::orthoRH_ZO(-halfW, halfW, -halfH, halfH, nearClip, farClip);
        } else {
            proj = glm::perspectiveRH_ZO(glm::radians(fovDeg), aspect, nearClip, farClip);
        }
        const glm::mat4 vp = proj * view;

        glm::vec3 sunDir{0.45f, -0.55f, 0.85f};
        GpuLight gpuLights[kMaxSceneLights]{};
        uint32_t activeLightCount = 0;

        const auto resolveLightDirection = [](const RenderLightData& light) {
            const float pitch = glm::radians(light.rotationEuler.x);
            const float yaw = glm::radians(light.rotationEuler.z);
            return glm::normalize(glm::vec3{
                std::cos(pitch) * std::sin(yaw),
                std::cos(pitch) * std::cos(yaw),
                std::max(0.20f, std::sin(pitch) + 0.7f)
            });
        };

        if (sceneView.lights.empty()) {
            gpuLights[0].posAndType = glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
            gpuLights[0].dirAndRange = glm::vec4(sunDir, 0.0f);
            gpuLights[0].colorAndIntensity = glm::vec4(1.0f, 0.96f, 0.90f, 1.2f);
            activeLightCount = 1;
        } else {
            for (const auto& light : sceneView.lights) {
                if (activeLightCount >= kMaxSceneLights) {
                    break;
                }
                const glm::vec3 direction = resolveLightDirection(light);
                if (light.type == 0) {
                    sunDir = direction;
                }
                GpuLight& packed = gpuLights[activeLightCount];
                packed.posAndType = glm::vec4(light.position, static_cast<float>(light.type));
                packed.dirAndRange = glm::vec4(light.type == 0 ? direction : -direction, light.range);
                packed.colorAndIntensity = glm::vec4(light.color, light.intensity);
                ++activeLightCount;
            }
        }

        m_LastFrameStats = RenderFrameStats{};

        if (m_SkyPSO && m_ShadingMode != 2) {
            {
                Diligent::MapHelper<SkyConstants> cb(m_ImmediateContext, m_SkyCB, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
                cb->invViewProj = glm::transpose(glm::inverse(vp));
                cb->sunDir = glm::vec4(sunDir, 1.0f);
                cb->skyTint = glm::vec4(skyTint, 1.0f);
            }
            m_ImmediateContext->SetPipelineState(m_SkyPSO);
            m_ImmediateContext->CommitShaderResources(m_SkySRB, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
            Diligent::DrawAttribs skyDraw{3, Diligent::DRAW_FLAG_VERIFY_ALL};
            m_ImmediateContext->Draw(skyDraw);
        }

        const bool useWire = (m_ShadingMode == 2 && m_MeshWireframePSO && m_MeshWireframeSRB);
        auto* activePSO = useWire ? m_MeshWireframePSO.RawPtr() : m_MeshPSO.RawPtr();
        auto* activeSRB = useWire ? m_MeshWireframeSRB.RawPtr() : m_MeshSRB.RawPtr();
        m_ImmediateContext->SetPipelineState(activePSO);
        const Diligent::Uint64 offset = 0;

        for (const auto& mesh : sceneView.meshes) {
            const GPUMesh* gpuPtr = ResolveImportedMesh(mesh.assetPath);
            if (!gpuPtr || gpuPtr->indexCount == 0) {
                continue;
            }

            const auto& gpu = *gpuPtr;
            const glm::mat4& model = mesh.worldMatrix;

            {
                Diligent::MapHelper<MeshConstants> cb(m_ImmediateContext, m_MeshCB, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
                cb->worldViewProj = glm::transpose(vp * model);
                cb->world = glm::transpose(model);
                cb->cameraPos = glm::vec4(camPos, 1.0f);
                cb->baseColor = mesh.color;
                cb->materialParams = glm::vec4(
                    mesh.metallic,
                    mesh.roughness,
                    m_ShadingMode == 1 ? 1.0f : 0.0f,
                    static_cast<float>(activeLightCount));
                for (size_t i = 0; i < kMaxSceneLights; ++i) {
                    cb->lights[i] = gpuLights[i];
                }
            }

            Diligent::IBuffer* vbs[] = {gpu.vertexBuffer};
            m_ImmediateContext->SetVertexBuffers(0, 1, vbs, &offset, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
            m_ImmediateContext->SetIndexBuffer(gpu.indexBuffer, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
            m_ImmediateContext->CommitShaderResources(activeSRB, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

            Diligent::DrawIndexedAttribs drawAttrs;
            drawAttrs.IndexType = Diligent::VT_UINT32;
            drawAttrs.NumIndices = gpu.indexCount;
            drawAttrs.Flags = Diligent::DRAW_FLAG_VERIFY_ALL;
            m_ImmediateContext->DrawIndexed(drawAttrs);

            ++m_LastFrameStats.meshCount;
            m_LastFrameStats.triangleCount += gpu.indexCount / 3;
        }

        if (m_GridPSO && m_ShowGrid) {
            {
                Diligent::MapHelper<GridConstants> cb(m_ImmediateContext, m_GridCB, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
                cb->viewProj = glm::transpose(vp);
                cb->cameraPos = glm::vec4(camPos, 1.0f);
            }

            Diligent::IBuffer* gridVBs[] = {m_GridVB};
            m_ImmediateContext->SetVertexBuffers(0, 1, gridVBs, &offset, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
            m_ImmediateContext->SetIndexBuffer(m_GridIB, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
            m_ImmediateContext->SetPipelineState(m_GridPSO);
            m_ImmediateContext->CommitShaderResources(m_GridSRB, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

            Diligent::DrawIndexedAttribs drawGrid;
            drawGrid.IndexType = Diligent::VT_UINT32;
            drawGrid.NumIndices = 6;
            drawGrid.Flags = Diligent::DRAW_FLAG_VERIFY_ALL;
            m_ImmediateContext->DrawIndexed(drawGrid);
        }

        m_LastFrameStats.debugLineCount = static_cast<uint32_t>(m_DebugLineVertices.size() / 2);

        if (m_DebugLinePSO && m_DebugLineSRB && !m_DebugLineVertices.empty()) {
            EnsureDebugLineBuffer(m_DebugLineVertices.size());
            if (m_DebugLineVB) {
                {
                    Diligent::MapHelper<DebugLineConstants> cb(m_ImmediateContext, m_DebugLineCB, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
                    cb->viewProj = glm::transpose(vp);
                }
                {
                    Diligent::MapHelper<DebugLineVertex> vertices(m_ImmediateContext, m_DebugLineVB, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
                    std::memcpy(vertices, m_DebugLineVertices.data(), m_DebugLineVertices.size() * sizeof(DebugLineVertex));
                }

                Diligent::IBuffer* lineVBs[] = {m_DebugLineVB};
                m_ImmediateContext->SetVertexBuffers(0, 1, lineVBs, &offset, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
                m_ImmediateContext->SetPipelineState(m_DebugLinePSO);
                m_ImmediateContext->CommitShaderResources(m_DebugLineSRB, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

                Diligent::DrawAttribs drawLines;
                drawLines.NumVertices = static_cast<Diligent::Uint32>(m_DebugLineVertices.size());
                drawLines.Flags = Diligent::DRAW_FLAG_VERIFY_ALL;
                m_ImmediateContext->Draw(drawLines);
            }
        }

        // Custom passes render into the offscreen viewport target before ImGui/present.
        for (const auto& pass : m_CustomPasses) {
            if (pass.callback) {
                pass.callback();
            }
        }

        m_DebugLineVertices.clear();

        // Restore main swapchain RTV for UI overlay pass
        auto* mainRTV = m_SwapChain->GetCurrentBackBufferRTV();
        auto* mainDSV = m_SwapChain->GetDepthBufferDSV();
        m_ImmediateContext->SetRenderTargets(1, &mainRTV, mainDSV, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    }

    void DiligentRenderer::EndFrame() {
        if (!m_SwapChain) {
            return;
        }

        if (m_UIOverlayCallback) {
            m_UIOverlayCallback();
        }

        m_SwapChain->Present(m_VSync ? 1 : 0);
    }

    void DiligentRenderer::Resize(uint32_t width, uint32_t height) {
        if (!m_SwapChain || width == 0 || height == 0) {
            return;
        }
        const auto& desc = m_SwapChain->GetDesc();
        if (desc.Width == width && desc.Height == height) {
            return;
        }
        m_SwapChain->Resize(width, height);
    }

    void DiligentRenderer::ResizeViewport(uint32_t width, uint32_t height) {
        if (width > 0 && height > 0 && (width != m_ViewportWidth || height != m_ViewportHeight)) {
            m_ViewportWidth = width;
            m_ViewportHeight = height;
            CreateViewportTargets(width, height);
        }
    }

}

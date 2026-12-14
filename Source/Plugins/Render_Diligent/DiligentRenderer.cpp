#include "Plugins/Render_Diligent/DiligentRenderer.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"

#include <algorithm>
#include <cctype>
#include <cmath>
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

#ifdef RVELENT_RENDERER_DILIGENT
    Scope<IRenderer> IRenderer::CreateDefault() {
        return CreateScope<DiligentRenderer>();
    }
#endif

    namespace {
        struct MeshConstants {
            glm::mat4 worldViewProj;
            glm::mat4 world;
            glm::vec4 cameraPos;
            glm::vec4 baseColor;
            glm::vec4 lightDirIntensity; // xyz = dir toward light, w = intensity
            glm::vec4 lightColor;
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
cbuffer Constants {
    float4x4 g_WorldViewProj;
    float4x4 g_World;
    float4   g_CameraPos;
    float4   g_BaseColor;
    float4   g_LightDirIntensity;
    float4   g_LightColor;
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
cbuffer Constants {
    float4x4 g_WorldViewProj;
    float4x4 g_World;
    float4   g_CameraPos;
    float4   g_BaseColor;
    float4   g_LightDirIntensity;
    float4   g_LightColor;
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

void main(in PSInput PSIn, out PSOutput PSOut) {
    if (g_LightDirIntensity.w < 0.0) {
        PSOut.Color = PSIn.Color;
        return;
    }
    float3 N = normalize(PSIn.Normal);
    float3 V = normalize(g_CameraPos.xyz - PSIn.WorldPos);
    float3 L = normalize(g_LightDirIntensity.xyz);
    float3 H = normalize(L + V);

    float hemi = N.z * 0.5 + 0.5;
    float3 ambient = lerp(float3(0.06, 0.07, 0.10), float3(0.18, 0.24, 0.34), hemi);
    float ndotl = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, H), 0.0), 48.0) * 0.60;
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.28;

    float3 lightContrib = g_LightColor.rgb * g_LightDirIntensity.w;
    float3 lit = PSIn.Color.rgb * (ambient + ndotl * lightContrib)
               + spec * lightContrib
               + rim  * float3(0.18, 0.54, 0.96);

    PSOut.Color = float4(lit, PSIn.Color.a);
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
        ? lerp(horizon, zenith, pow(up, 0.55))
        : lerp(horizon * 0.55, ground, pow(-up, 0.45));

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
        CreateSceneBuffers();
        CreateViewportTargets(m_ViewportWidth, m_ViewportHeight);
        m_AssetImporter = IAssetImporter::CreateDefault();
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

    void DiligentRenderer::Shutdown() {
        if (m_ImmediateContext) {
            m_ImmediateContext->Flush();
        }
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
        m_AssetImporter.reset();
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

    void DiligentRenderer::RenderScene(const Scene& scene) {
        if (!m_ImmediateContext || !m_ViewportRTV || !m_MeshPSO) {
            return;
        }

        auto* rtv = m_ViewportRTV.RawPtr();
        auto* dsv = m_ViewportDSV.RawPtr();
        m_ImmediateContext->SetRenderTargets(1, &rtv, dsv, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

        const auto& registry = scene.GetRegistry();

        glm::vec3 skyTint{0.105f, 0.135f, 0.185f};
        float vpClear[4] = {0.085f, 0.095f, 0.125f, 1.0f};
        auto settingsView = registry.view<SceneSettingsComponent>();
        if (settingsView.begin() != settingsView.end()) {
            const auto& sc = settingsView.get<SceneSettingsComponent>(*settingsView.begin());
            skyTint = sc.skyClearColor;
            vpClear[0] = sc.skyClearColor.r;
            vpClear[1] = sc.skyClearColor.g;
            vpClear[2] = sc.skyClearColor.b;
        }
        m_ImmediateContext->ClearRenderTarget(rtv, vpClear, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
        if (dsv) {
            m_ImmediateContext->ClearDepthStencil(dsv, Diligent::CLEAR_DEPTH_FLAG, 1.0f, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
        }

        glm::vec3 camPos{0.0f, -6.2f, 2.8f};
        glm::vec3 camRot{-16.0f, 0.0f, 90.0f};
        float fovDeg = 45.0f;
        float nearClip = 0.1f;
        float farClip = 200.0f;
        auto camView = registry.view<TransformComponent, CameraComponent>();
        for (auto e : camView) {
            const auto& cam = camView.get<CameraComponent>(e);
            if (cam.primary) {
                const auto& tr = camView.get<TransformComponent>(e);
                camPos = tr.position;
                camRot = tr.rotationEuler;
                fovDeg = cam.fovDegrees;
                nearClip = cam.nearClip;
                farClip = cam.farClip;
                break;
            }
        }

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

        glm::vec3 lightDir{0.45f, -0.55f, 0.85f};
        glm::vec3 lightColor{1.0f, 0.96f, 0.90f};
        float lightIntensity = 1.2f;
        auto lightView = registry.view<TransformComponent, LightComponent>();
        for (auto e : lightView) {
            const auto& lt = lightView.get<LightComponent>(e);
            const auto& tr = lightView.get<TransformComponent>(e);
            const float pitch = glm::radians(tr.rotationEuler.x);
            const float yaw = glm::radians(tr.rotationEuler.z);
            lightDir = glm::normalize(glm::vec3{
                std::cos(pitch) * std::sin(yaw),
                std::cos(pitch) * std::cos(yaw),
                std::max(0.20f, std::sin(pitch) + 0.7f)
            });
            lightColor = lt.color;
            lightIntensity = lt.intensity;
            break;
        }

        if (m_SkyPSO && m_ShadingMode != 2) {
            {
                Diligent::MapHelper<SkyConstants> cb(m_ImmediateContext, m_SkyCB, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
                cb->invViewProj = glm::transpose(glm::inverse(vp));
                cb->sunDir = glm::vec4(lightDir, 1.0f);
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

        auto meshView = registry.view<TransformComponent, MeshComponent>();
        for (auto e : meshView) {
            const auto& mesh = meshView.get<MeshComponent>(e);
            if (!mesh.visible) {
                continue;
            }

            const GPUMesh* gpuPtr = ResolveImportedMesh(mesh.assetPath);
            if (!gpuPtr || gpuPtr->indexCount == 0) {
                continue;
            }

            const auto& gpu = *gpuPtr;
            const glm::mat4& model = meshView.get<TransformComponent>(e).GetWorldMatrix();

            {
                Diligent::MapHelper<MeshConstants> cb(m_ImmediateContext, m_MeshCB, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
                cb->worldViewProj = glm::transpose(vp * model);
                cb->world = glm::transpose(model);
                cb->cameraPos = glm::vec4(camPos, 1.0f);
                cb->baseColor = mesh.color;
                cb->lightDirIntensity = glm::vec4(lightDir, m_ShadingMode == 1 ? -1.0f : lightIntensity);
                cb->lightColor = glm::vec4(lightColor, 1.0f);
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
        if (m_SwapChain && width > 0 && height > 0) {
            m_SwapChain->Resize(width, height);
        }
    }

    void DiligentRenderer::ResizeViewport(uint32_t width, uint32_t height) {
        if (width > 0 && height > 0 && (width != m_ViewportWidth || height != m_ViewportHeight)) {
            m_ViewportWidth = width;
            m_ViewportHeight = height;
            CreateViewportTargets(width, height);
        }
    }

}

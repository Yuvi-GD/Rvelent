#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>
#include "Addons/Modules/Rendering/Render_Diligent/Source/MeshGenerator.h"
#include "Interfaces/Assets/IAssetImporter.h"
#include "Interfaces/Render/IRenderer.h"
#include "Render_Diligent/RenderDiligentService.h"

#include <Common/interface/RefCntAutoPtr.hpp>
#include <Graphics/GraphicsEngine/interface/Buffer.h>
#include <Graphics/GraphicsEngine/interface/DeviceContext.h>
#include <Graphics/GraphicsEngine/interface/PipelineState.h>
#include <Graphics/GraphicsEngine/interface/RenderDevice.h>
#include <Graphics/GraphicsEngine/interface/ShaderResourceBinding.h>
#include <Graphics/GraphicsEngine/interface/SwapChain.h>
#include <Graphics/GraphicsEngine/interface/Texture.h>

namespace Rvelent {

    class DiligentRenderer final : public IRenderer, public IRenderDiligentService {
    public:
        DiligentRenderer() = default;
        ~DiligentRenderer() override;

        Result<void> Initialize(const RenderInitParams& params) override;
        void Shutdown() override;

        void BeginFrame() override;
        void RenderScene(const RenderSceneView& view) override;
        void EndFrame() override;

        void Resize(uint32_t width, uint32_t height) override;
        void ResizeViewport(uint32_t width, uint32_t height) override;
        void SetGridVisible(bool visible) override { m_ShowGrid = visible; }
        void SetScenePaused(bool paused) override { m_Paused = paused; }
        void SetOrthographic(bool ortho) override { m_Orthographic = ortho; }
        void SetShadingMode(uint8_t mode) override { m_ShadingMode = mode; }
        std::string_view GetBackendName() const override { return "DiligentEngine"; }

        void SetUIOverlayCallback(UIOverlayCallback callback) override {
            m_UIOverlayCallback = std::move(callback);
        }

        void* GetNativeDevice() const override { return m_Device.RawPtr(); }
        void* GetNativeContext() const override { return m_ImmediateContext.RawPtr(); }
        void* GetNativeSwapChain() const override { return m_SwapChain.RawPtr(); }
        void* GetViewportTexture() const override { return m_ViewportSRV.RawPtr(); }

        // IRenderDiligentService
        void DrawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color) override;
        void DrawBox(const glm::vec3& center, const glm::vec3& halfExtents, const glm::vec4& color,
                     const glm::mat4& worldTransform = glm::mat4(1.0f)) override;
        void DrawWireSphere(const glm::vec3& center, float radius, const glm::vec4& color,
                            int segments = 16) override;
        void RegisterCustomPass(std::string_view passId, CustomPassCallback callback) override;
        void UnregisterCustomPass(std::string_view passId) override;
        RenderFrameStats GetLastFrameStats() const override { return m_LastFrameStats; }

    private:
        struct GPUMesh {
            Diligent::RefCntAutoPtr<Diligent::IBuffer> vertexBuffer;
            Diligent::RefCntAutoPtr<Diligent::IBuffer> indexBuffer;
            uint32_t indexCount = 0;
            bool failed = false;
            std::filesystem::file_time_type lastWriteTime{};
        };

        struct DebugLineVertex {
            glm::vec3 position{0.0f};
            glm::vec4 color{1.0f};
        };

        struct CustomPass {
            std::string id;
            CustomPassCallback callback;
        };

        void CreateMeshPipeline();
        void CreateSkyPipeline();
        void CreateGridPipeline();
        void CreateDebugLinePipeline();
        void CreateSceneBuffers();
        void CreateViewportTargets(uint32_t width, uint32_t height);
        void EnsureDebugLineBuffer(size_t vertexCount);
        GPUMesh UploadMeshData(const MeshData& data);
        const GPUMesh* ResolveImportedMesh(const std::string& virtualPath);

        Diligent::RefCntAutoPtr<Diligent::IRenderDevice> m_Device;
        Diligent::RefCntAutoPtr<Diligent::IDeviceContext> m_ImmediateContext;
        Diligent::RefCntAutoPtr<Diligent::ISwapChain> m_SwapChain;

        // Lit 3D Mesh Pipeline & Preset Cache
        Diligent::RefCntAutoPtr<Diligent::IPipelineState> m_MeshPSO;
        Diligent::RefCntAutoPtr<Diligent::IPipelineState> m_MeshWireframePSO;
        Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> m_MeshSRB;
        Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> m_MeshWireframeSRB;
        Diligent::RefCntAutoPtr<Diligent::IBuffer> m_MeshCB;
        std::array<GPUMesh, 5> m_PresetMeshes;
        std::unordered_map<std::string, GPUMesh> m_ImportedMeshCache;
        IAssetImporter* m_AssetImporter = nullptr;

        // Procedural Atmospheric Sky
        Diligent::RefCntAutoPtr<Diligent::IPipelineState> m_SkyPSO;
        Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> m_SkySRB;
        Diligent::RefCntAutoPtr<Diligent::IBuffer> m_SkyCB;

        // Procedural Ground Grid
        Diligent::RefCntAutoPtr<Diligent::IPipelineState> m_GridPSO;
        Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> m_GridSRB;
        Diligent::RefCntAutoPtr<Diligent::IBuffer> m_GridVB;
        Diligent::RefCntAutoPtr<Diligent::IBuffer> m_GridIB;
        Diligent::RefCntAutoPtr<Diligent::IBuffer> m_GridCB;

        // Batched 3D Debug Lines
        Diligent::RefCntAutoPtr<Diligent::IPipelineState> m_DebugLinePSO;
        Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> m_DebugLineSRB;
        Diligent::RefCntAutoPtr<Diligent::IBuffer> m_DebugLineCB;
        Diligent::RefCntAutoPtr<Diligent::IBuffer> m_DebugLineVB;
        std::vector<DebugLineVertex> m_DebugLineVertices;
        size_t m_DebugLineCapacity = 0;
        std::vector<CustomPass> m_CustomPasses;
        RenderFrameStats m_LastFrameStats;

        // Offscreen Viewport Targets
        Diligent::RefCntAutoPtr<Diligent::ITexture> m_ViewportColorTex;
        Diligent::RefCntAutoPtr<Diligent::ITextureView> m_ViewportRTV;
        Diligent::RefCntAutoPtr<Diligent::ITextureView> m_ViewportSRV;
        Diligent::RefCntAutoPtr<Diligent::ITexture> m_ViewportDepthTex;
        Diligent::RefCntAutoPtr<Diligent::ITextureView> m_ViewportDSV;

        uint32_t m_ViewportWidth = 1280;
        uint32_t m_ViewportHeight = 720;
        bool m_ShowGrid = true;
        bool m_Paused = false;
        bool m_Orthographic = false;
        uint8_t m_ShadingMode = 0;

        UIOverlayCallback m_UIOverlayCallback;
        bool m_VSync = true;
    };

}

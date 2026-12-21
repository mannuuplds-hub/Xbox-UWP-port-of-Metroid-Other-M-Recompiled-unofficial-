// Prueba de viabilidad: ¿Dawn (D3D12) pinta en un CoreWindow UWP en Xbox?
// Fondo verde oscuro = Dawn creó instancia, adaptador, dispositivo y superficie.
// Triángulo rojo      = además compiló el shader (WGSL -> HLSL -> d3dcompiler_47) y dibujó.
// Todo lo que pasa se escribe en LocalState\dawn-test.log (se baja desde Device Portal).

#include <windows.h>
#include <cstring>
#include <unknwn.h>
#include <d3d12.h>
#include <d3dcompiler.h>

#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.UI.Core.h>

#include <webgpu/webgpu_cpp.h>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>

using namespace winrt;
using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::UI::Core;

namespace {

std::ofstream g_log;

// Cada arranque de la app prueba una variante (el número se guarda en LocalState\variant.txt).
int g_variant = 0;
bool g_lost = false;
const char* kVariantName[] = {"Dawn normal", "D3D12 puro SM 5.0", "D3D12 puro SM 5.1"};
constexpr int kVariants = 3;

void Log(const std::string& line) {
    if (g_log.is_open()) {
        g_log << line << std::endl;
    }
}

std::string ToStd(wgpu::StringView v) {
    return std::string(v.data ? v.data : "", v.data ? (v.length == WGPU_STRLEN ? std::strlen(v.data) : v.length) : 0);
}

const char* kShader = R"(
@vertex fn vs(@builtin(vertex_index) i : u32) -> @builtin(position) vec4f {
    var p = array<vec2f, 3>(vec2f(0.0, 0.6), vec2f(-0.6, -0.6), vec2f(0.6, -0.6));
    return vec4f(p[i], 0.0, 1.0);
}
@fragment fn fs() -> @location(0) vec4f {
    return vec4f(1.0, 0.0, 0.0, 1.0);
}
)";

struct Gfx {
    wgpu::Instance instance;
    wgpu::Adapter adapter;
    wgpu::Device device;
    wgpu::Queue queue;
    wgpu::Surface surface;
    wgpu::RenderPipeline pipeline;
    wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
    bool pipelineOk = false;
};

// Sonda: crear un buffer chico obliga a Dawn a llamar a D3D12. Si la GPU ya murió,
// el DEVICE LOST sale en el log antes del "sonda:" de ese punto.
void Probe(Gfx& g, const char* where) {
    wgpu::BufferDescriptor bd{};
    bd.size = 256;
    bd.usage = wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst;
    wgpu::Buffer buffer = g.device.CreateBuffer(&bd);
    g.instance.ProcessEvents();
    Log(std::string("sonda: ") + where);
}

bool InitGfx(Gfx& g, void* coreWindow, uint32_t width, uint32_t height) {
    // 1) Instancia (con TimedWaitAny para poder esperar callbacks de forma síncrona)
    wgpu::InstanceDescriptor id{};
    static constexpr auto kTimedWaitAny = wgpu::InstanceFeatureName::TimedWaitAny;
    id.requiredFeatureCount = 1;
    id.requiredFeatures = &kTimedWaitAny;
    g.instance = wgpu::CreateInstance(&id);
    if (!g.instance) { Log("FAIL: CreateInstance"); return false; }
    Log("OK: instancia creada");

    // 2) Superficie desde el CoreWindow
    wgpu::SurfaceDescriptorFromWindowsCoreWindow cw{};
    cw.coreWindow = coreWindow;
    wgpu::SurfaceDescriptor sd{};
    sd.nextInChain = &cw;
    g.surface = g.instance.CreateSurface(&sd);
    if (!g.surface) { Log("FAIL: CreateSurface (CoreWindow)"); return false; }
    Log("OK: superficie CoreWindow creada");

    // 3) Adaptador D3D12
    wgpu::RequestAdapterOptions ao{};
    ao.backendType = wgpu::BackendType::D3D12;
    ao.compatibleSurface = g.surface;
    g.instance.WaitAny(
        g.instance.RequestAdapter(&ao, wgpu::CallbackMode::WaitAnyOnly,
            [&](wgpu::RequestAdapterStatus st, wgpu::Adapter a, wgpu::StringView msg) {
                if (st != wgpu::RequestAdapterStatus::Success) {
                    Log("FAIL: RequestAdapter: " + ToStd(msg));
                    return;
                }
                g.adapter = std::move(a);
            }),
        UINT64_MAX);
    if (!g.adapter) return false;

    wgpu::AdapterInfo info{};
    g.adapter.GetInfo(&info);
    Log("OK: adaptador: " + ToStd(info.vendor) + " | " + ToStd(info.device) + " | " + ToStd(info.description));

    // 4) Dispositivo
    wgpu::DeviceDescriptor dd{};
    dd.SetUncapturedErrorCallback(
        [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView msg) {
            Log("ERROR de Dawn (" + std::to_string(static_cast<int>(type)) + "): " + ToStd(msg));
        });
    dd.SetDeviceLostCallback(wgpu::CallbackMode::AllowSpontaneous,
        [](const wgpu::Device&, wgpu::DeviceLostReason reason, wgpu::StringView msg) {
            g_lost = true;
            Log("DEVICE LOST (" + std::to_string(static_cast<int>(reason)) + "): " + ToStd(msg));
        });
    g.instance.WaitAny(
        g.adapter.RequestDevice(&dd, wgpu::CallbackMode::WaitAnyOnly,
            [&](wgpu::RequestDeviceStatus st, wgpu::Device d, wgpu::StringView msg) {
                if (st != wgpu::RequestDeviceStatus::Success) {
                    Log("FAIL: RequestDevice: " + ToStd(msg));
                    return;
                }
                g.device = std::move(d);
            }),
        UINT64_MAX);
    if (!g.device) return false;
    g.queue = g.device.GetQueue();
    Log("OK: dispositivo D3D12 creado");
    Probe(g, "tras crear el dispositivo");

    // 5) Configurar la superficie
    wgpu::SurfaceCapabilities caps{};
    g.surface.GetCapabilities(g.adapter, &caps);
    if (caps.formatCount == 0 || caps.presentModeCount == 0) {
        Log("FAIL: la superficie no reporta formatos o modos de presentación");
        return false;
    }
    g.format = caps.formats[0];
    wgpu::SurfaceConfiguration sc{};
    sc.device = g.device;
    sc.format = g.format;
    sc.width = width;
    sc.height = height;
    sc.presentMode = caps.presentModes[0];
    Log("Configurando superficie: formato=" + std::to_string(static_cast<int>(sc.format)) +
        " presentMode=" + std::to_string(static_cast<int>(sc.presentMode)));
    g.surface.Configure(&sc);
    Log("OK: superficie configurada " + std::to_string(width) + "x" + std::to_string(height));
    Probe(g, "tras configurar la superficie");

    // 6) Pipeline (aquí es donde se prueba el compilador de shaders en la consola)
    wgpu::ShaderSourceWGSL wgsl{};
    wgsl.code = wgpu::StringView{kShader};
    wgpu::ShaderModuleDescriptor smd{};
    smd.nextInChain = &wgsl;
    wgpu::ShaderModule module = g.device.CreateShaderModule(&smd);

    wgpu::ColorTargetState target{};
    target.format = g.format;
    wgpu::FragmentState fs{};
    fs.module = module;
    fs.entryPoint = "fs";
    fs.targetCount = 1;
    fs.targets = &target;
    wgpu::RenderPipelineDescriptor rp{};
    rp.vertex.module = module;
    rp.vertex.entryPoint = "vs";
    rp.fragment = &fs;
    g.pipeline = g.device.CreateRenderPipeline(&rp);
    g.pipelineOk = static_cast<bool>(g.pipeline);
    Log(g.pipelineOk ? "OK: pipeline creado (shader compilado)" : "FAIL: pipeline no se pudo crear");
    Probe(g, "tras crear el pipeline");
    Log("RESULTADO variante " + std::to_string(g_variant) + " (" + kVariantName[g_variant] + "): " +
        (g_lost ? "FALLA" : "OK"));
    return true;  // con fondo verde ya sabemos que lo básico funciona
}

void DrawFrame(Gfx& g) {
    static bool first = true;  // los pasos solo se registran en el primer cuadro
    auto Step = [](const char* s) { if (first) Log(std::string("cuadro 1: ") + s); };
    Step("pidiendo textura");
    wgpu::SurfaceTexture st{};
    g.surface.GetCurrentTexture(&st);
    if (st.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal &&
        st.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal) {
        static bool logged = false;
        if (!logged) { Log("WARN: GetCurrentTexture status=" + std::to_string(static_cast<int>(st.status))); logged = true; }
        return;
    }
    Step("textura obtenida");
    if (first) Probe(g, "tras obtener la textura");
    wgpu::RenderPassColorAttachment ca{};
    ca.view = st.texture.CreateView();
    Step("vista creada");
    ca.loadOp = wgpu::LoadOp::Clear;
    ca.storeOp = wgpu::StoreOp::Store;
    ca.clearValue = {0.0, 0.25, 0.0, 1.0};  // verde oscuro
    wgpu::RenderPassDescriptor rpd{};
    rpd.colorAttachmentCount = 1;
    rpd.colorAttachments = &ca;

    wgpu::CommandEncoder enc = g.device.CreateCommandEncoder();
    wgpu::RenderPassEncoder pass = enc.BeginRenderPass(&rpd);
    if (g.pipelineOk) {
        pass.SetPipeline(g.pipeline);
        pass.Draw(3);
    }
    pass.End();
    wgpu::CommandBuffer cmd = enc.Finish();
    Step("comandos grabados");
    g.queue.Submit(1, &cmd);
    Step("comandos enviados");
    g.surface.Present();
    Step("Present hecho");
    first = false;
    g.instance.ProcessEvents();
}

// --- D3D12 puro, sin Dawn: ¿el driver aguanta un pipeline mínimo compilado con FXC? ---
const char* kHlsl = R"(
float4 vs(uint i : SV_VertexID) : SV_Position {
    float2 p = i == 0 ? float2(0.0, 0.6) : (i == 1 ? float2(-0.6, -0.6) : float2(0.6, -0.6));
    return float4(p, 0.0, 1.0);
}
float4 ps() : SV_Target { return float4(1.0, 0.0, 0.0, 1.0); }
)";

bool Check(const char* what, HRESULT hr) {
    char code[16];
    std::snprintf(code, sizeof(code), "0x%08X", static_cast<unsigned>(hr));
    Log(std::string(SUCCEEDED(hr) ? "OK: " : "FAIL: ") + what + " " + code);
    return SUCCEEDED(hr);
}

bool RunRawTest(const char* vsProfile, const char* psProfile) {
    com_ptr<ID3D12Device> device;
    if (!Check("D3D12CreateDevice", D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0,
            __uuidof(ID3D12Device), device.put_void()))) return false;

    com_ptr<ID3DBlob> vs, ps, rsBlob, err;
    if (!Check("compilar VS", D3DCompile(kHlsl, std::strlen(kHlsl), nullptr, nullptr, nullptr,
            "vs", vsProfile, 0, 0, vs.put(), err.put()))) return false;
    err = nullptr;
    if (!Check("compilar PS", D3DCompile(kHlsl, std::strlen(kHlsl), nullptr, nullptr, nullptr,
            "ps", psProfile, 0, 0, ps.put(), err.put()))) return false;
    err = nullptr;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    if (!Check("serializar root signature", D3D12SerializeRootSignature(&rsd,
            D3D_ROOT_SIGNATURE_VERSION_1, rsBlob.put(), err.put()))) return false;
    com_ptr<ID3D12RootSignature> rs;
    if (!Check("CreateRootSignature", device->CreateRootSignature(0, rsBlob->GetBufferPointer(),
            rsBlob->GetBufferSize(), __uuidof(ID3D12RootSignature), rs.put_void()))) return false;

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = rs.get();
    pd.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
    pd.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
    pd.BlendState.RenderTarget[0] = {FALSE, FALSE,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL};
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pd.RasterizerState.DepthClipEnable = TRUE;
    pd.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    pd.DepthStencilState.FrontFace = {D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP,
        D3D12_STENCIL_OP_KEEP, D3D12_COMPARISON_FUNC_ALWAYS};
    pd.DepthStencilState.BackFace = pd.DepthStencilState.FrontFace;
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.NumRenderTargets = 1;
    pd.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM;
    pd.SampleDesc.Count = 1;
    com_ptr<ID3D12PipelineState> pso;
    if (!Check("CreateGraphicsPipelineState", device->CreateGraphicsPipelineState(&pd,
            __uuidof(ID3D12PipelineState), pso.put_void()))) return false;
    if (!Check("estado tras el pipeline", device->GetDeviceRemovedReason())) return false;

    // Dawn puede pedir el blob en caché del pipeline; se prueba por separado.
    com_ptr<ID3DBlob> cached;
    Check("GetCachedBlob", pso->GetCachedBlob(cached.put()));
    return Check("estado tras GetCachedBlob", device->GetDeviceRemovedReason());
}

struct App : implements<App, IFrameworkViewSource, IFrameworkView> {
    CoreWindow m_window{nullptr};
    Gfx m_gfx;
    bool m_ready = false;
    bool m_closed = false;

    IFrameworkView CreateView() { return *this; }

    void Initialize(CoreApplicationView const&) {
        try {
            auto folder = Windows::Storage::ApplicationData::Current().LocalFolder().Path();
            const std::string dir = to_string(folder);
            {
                std::ifstream in(dir + "\\variant.txt");
                if (!(in >> g_variant) || g_variant < 0 || g_variant >= kVariants) g_variant = 0;
            }
            std::ofstream(dir + "\\variant.txt", std::ios::trunc) << (g_variant + 1) % kVariants;
            // La variante 0 empieza el log de cero; las demás se agregan al final.
            g_log.open(dir + "\\dawn-test.log", g_variant == 0 ? std::ios::trunc : std::ios::app);
        } catch (...) {}
        Log("== Prueba Dawn UWP: variante " + std::to_string(g_variant) + " (" + kVariantName[g_variant] + ") ==");
    }

    void SetWindow(CoreWindow const& w) {
        m_window = w;
        m_window.Closed([this](auto&&, auto&&) { m_closed = true; });
    }

    void Load(hstring const&) {}

    void Run() {
        m_window.Activate();
        auto b = m_window.Bounds();
        // En Xbox el CoreWindow suele ser 1920x1080; se registra por si no.
        uint32_t w = static_cast<uint32_t>(b.Width), h = static_cast<uint32_t>(b.Height);
        Log("CoreWindow Bounds: " + std::to_string(w) + "x" + std::to_string(h));
        try {
            if (g_variant == 0) {
                m_ready = InitGfx(m_gfx, get_abi(m_window), w, h);
            } else {
                // Sin Dawn no se dibuja nada (pantalla negra); el resultado queda en el log.
                const bool ok = g_variant == 1 ? RunRawTest("vs_5_0", "ps_5_0") : RunRawTest("vs_5_1", "ps_5_1");
                Log("RESULTADO variante " + std::to_string(g_variant) + " (" + kVariantName[g_variant] + "): " +
                    (ok ? "OK" : "FALLA"));
            }
        } catch (std::exception const& e) {
            Log(std::string("EXCEPCION en InitGfx: ") + e.what());
        } catch (...) {
            Log("EXCEPCION desconocida en InitGfx");
        }

        uint64_t frame = 0;
        auto dispatcher = m_window.Dispatcher();
        while (!m_closed) {
            dispatcher.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
            if (m_ready) {
                DrawFrame(m_gfx);
                ++frame;
                if (frame == 1 || frame == 60 || frame == 600) {
                    Log("frame " + std::to_string(frame) + " presentado");
                }
            }
        }
        Log("== fin (ventana cerrada) ==");
    }

    void Uninitialize() { g_log.close(); }
};

}  // namespace

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    CoreApplication::Run(make<App>());
    return 0;
}

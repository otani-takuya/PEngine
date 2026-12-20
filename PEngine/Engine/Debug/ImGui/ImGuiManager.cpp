#include "ImGuiManager.h"

#include <algorithm>
#include <cassert>

#ifdef USE_IMGUI
#include "Engine/Graphics/Descriptor/SrvManager.h"
#include "externals/imgui/imgui.h"
#include "externals/imgui/backends/imgui_impl_dx12.h"
#include "externals/imgui/backends/imgui_impl_win32.h"

#include <cstdlib>
#include <limits>
#include <new>

// Win32バックエンドのヘッダーでは意図的に宣言が省略されている。
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
    // 確保コールバックに失敗を返すAPIがないため、無効なハンドルを
    // GPUへ渡す前に停止する。公式バックエンドは変更しない。
    [[noreturn]] void ReportSrvFailure(const char* message) noexcept {
        OutputDebugStringA(message);
        std::abort();
    }
}
#endif

// ========================================
// デストラクタ・初期化
// ========================================
ImGuiManager::~ImGuiManager() {
    // GPU待機や借用リソースの寿命を保証できないため、自動終了しない。
    assert(context_ == nullptr && "Call Finalize before destruction.");
}

bool ImGuiManager::Initialize(const InitializeInfo& info) {
#ifdef USE_IMGUI
    // 単一コンテキストを前提とする。既存のコンテキストは破棄しない。
    if (context_ || ImGui::GetCurrentContext() || !info.hwnd ||
        !info.device || !info.commandQueue || !info.srvManager ||
        info.numFramesInFlight == 0 ||
        info.numFramesInFlight > static_cast<uint32_t>((std::numeric_limits<int>::max)()) ||
        info.rtvFormat == DXGI_FORMAT_UNKNOWN) {
        return false;
    }

    // 既存のShader VisibleなSRVヒープを借用する。
    auto* heap = info.srvManager->GetDescriptorHeap();
    if (!heap || !info.srvManager->CanAllocate()) {
        return false;
    }
    const auto desc = heap->GetDesc();
    if (desc.Type != D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV ||
        !(desc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE) ||
        info.commandQueue->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT) {
        return false;
    }

    // 所有番号の配列を事前確保し、コールバック内での再確保を防ぐ。
    try {
        allocatedSrvIndices_.reserve(info.srvManager->GetCapacity());
    }
    catch (const std::bad_alloc&) {
        return false;
    }
    srvManager_ = info.srvManager;

    IMGUI_CHECKVERSION();
    context_ = ImGui::CreateContext();
    if (!context_) {
        srvManager_ = nullptr;
        return false;
    }
    ImGui::SetCurrentContext(context_);
    ImGui::StyleColorsDark();

    // Win32を先に初期化し、失敗時は作成済みのものだけを終了する。
    isWin32Initialized_ = ImGui_ImplWin32_Init(info.hwnd);
    if (!isWin32Initialized_) {
        Finalize();
        return false;
    }

    // 新しいDX12初期化API。UserDataには非所有のthisを渡す。
    ImGui_ImplDX12_InitInfo dx12Info{};
    dx12Info.Device = info.device;
    dx12Info.CommandQueue = info.commandQueue;
    dx12Info.NumFramesInFlight = static_cast<int>(info.numFramesInFlight);
    dx12Info.RTVFormat = info.rtvFormat;
    dx12Info.DSVFormat = info.dsvFormat;
    dx12Info.UserData = this;
    dx12Info.SrvDescriptorHeap = heap;
    dx12Info.SrvDescriptorAllocFn = &ImGuiManager::AllocateSrv;
    dx12Info.SrvDescriptorFreeFn = &ImGuiManager::FreeSrv;

    isDx12Initialized_ = ImGui_ImplDX12_Init(&dx12Info);
    if (!isDx12Initialized_) {
        Finalize();
        return false;
    }

    // フォントの生成・更新は新しいバックエンドに任せる。
    frameState_ = FrameState::kIdle;
    isInitialized_ = true;
#else
    // 非Debug構成では公式ImGuiを参照せず、正常扱いにする。
    (void)info;
#endif
    return true;
}

// ========================================
// フレーム開始・確定・描画
// ========================================
void ImGuiManager::BeginFrame() {
#ifdef USE_IMGUI
    if (!isInitialized_) { return; }
    assert(frameState_ == FrameState::kIdle);
    if (frameState_ != FrameState::kIdle) { return; }

    // 呼び出し元が前フレームのGPU処理完了を保証すること。
    ImGui::SetCurrentContext(context_);
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    frameState_ = FrameState::kBuilding;
#endif
}

void ImGuiManager::EndFrame() {
#ifdef USE_IMGUI
    if (!isInitialized_) { return; }
    assert(frameState_ == FrameState::kBuilding);
    if (frameState_ != FrameState::kBuilding) { return; }

    ImGui::SetCurrentContext(context_);
    ImGui::Render();
    frameState_ = FrameState::kReadyToDraw;
#endif
}

void ImGuiManager::Draw(ID3D12GraphicsCommandList* commandList) {
#ifdef USE_IMGUI
    if (!isInitialized_) { return; }
    assert(commandList && frameState_ == FrameState::kReadyToDraw);
    if (!commandList || frameState_ != FrameState::kReadyToDraw) { return; }

    // 描画先と共通ヒープは呼び出し元が設定済みであること。
    // コマンドリストの実行やPresentはDirectXCommonに任せる。
    ImGui::SetCurrentContext(context_);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);
    frameState_ = FrameState::kIdle;
#else
    (void)commandList;
#endif
}

// ========================================
// 終了処理・Windowsメッセージ連携
// ========================================
void ImGuiManager::Finalize() {
#ifdef USE_IMGUI
    if (!context_) { return; }

    // 呼び出し元がGPUを待機し、借用リソースを保持していること。
    isInitialized_ = false;
    ImGui::SetCurrentContext(context_);
    if (frameState_ == FrameState::kBuilding) {
        ImGui::EndFrame();
    }
    frameState_ = FrameState::kIdle;

    // DX12終了時のSRV解放コールバックに備え、SrvManagerを保持する。
    if (isDx12Initialized_) {
        ImGui_ImplDX12_Shutdown();
        isDx12Initialized_ = false;
    }
    if (isWin32Initialized_) {
        ImGui_ImplWin32_Shutdown();
        isWin32Initialized_ = false;
    }
    ImGui::DestroyContext(context_);
    context_ = nullptr;

    // 通常はバックエンド側の解放処理で空になる。残存分のみ返却する。
    // GPU待機済みで、自分が所有する番号に限定する。
    for (uint32_t index : allocatedSrvIndices_) {
        srvManager_->Free(index);
    }
    allocatedSrvIndices_.clear();
    srvManager_ = nullptr;
#endif
}

LRESULT ImGuiManager::HandleMessage(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
#ifdef USE_IMGUI
    if (isInitialized_ && isWin32Initialized_) {
        ImGui::SetCurrentContext(context_);
        return ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);
    }
#else
    (void)hwnd;
    (void)msg;
    (void)wParam;
    (void)lParam;
#endif
    return 0;
}

bool ImGuiManager::OwnsSrv(uint32_t srvIndex) const noexcept {
    return std::find(allocatedSrvIndices_.begin(), allocatedSrvIndices_.end(),
        srvIndex) != allocatedSrvIndices_.end();
}

// ========================================
// 共通SRVヒープとの連携
// ========================================
#ifdef USE_IMGUI
void ImGuiManager::AllocateSrv(
    ImGui_ImplDX12_InitInfo* info,
    D3D12_CPU_DESCRIPTOR_HANDLE* outCpuHandle,
    D3D12_GPU_DESCRIPTOR_HANDLE* outGpuHandle) {
    auto* self = info ? static_cast<ImGuiManager*>(info->UserData) : nullptr;
    if (!self || !self->srvManager_ || !outCpuHandle || !outGpuHandle) {
        ReportSrvFailure("ImGuiManager: invalid SRV allocation arguments.\n");
    }

    // TextureManagerやParticleManagerが使用中の番号は割り当てられない。
    auto& srv = *self->srvManager_;
    const uint32_t index = srv.Allocate();
    if (index == SrvManager::kInvalidSrvIndex) {
        ReportSrvFailure("ImGuiManager: shared SRV heap is full.\n");
    }
    const auto cpu = srv.GetCPUHandle(index);
    const auto gpu = srv.GetGPUHandle(index);
    if (!cpu.ptr || !gpu.ptr || self->OwnsSrv(index) ||
        self->allocatedSrvIndices_.size() == self->allocatedSrvIndices_.capacity()) {
        ReportSrvFailure("ImGuiManager: invalid SRV allocation state.\n");
    }
    self->allocatedSrvIndices_.push_back(index);
    *outCpuHandle = cpu;
    *outGpuHandle = gpu;
}

void ImGuiManager::FreeSrv(
    ImGui_ImplDX12_InitInfo* info,
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle,
    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle) {
    auto* self = info ? static_cast<ImGuiManager*>(info->UserData) : nullptr;
    if (!self || !self->srvManager_ || !cpuHandle.ptr || !gpuHandle.ptr) {
        ReportSrvFailure("ImGuiManager: invalid SRV release arguments.\n");
    }

    // CPU/GPUの両ハンドルが一致する、自分の所有番号だけを返却する。
    auto& srv = *self->srvManager_;
    auto& indices = self->allocatedSrvIndices_;
    const auto it = std::find_if(indices.begin(), indices.end(), [&](uint32_t index) {
        return srv.IsAllocated(index) && srv.GetCPUHandle(index).ptr == cpuHandle.ptr &&
            srv.GetGPUHandle(index).ptr == gpuHandle.ptr;
        });
    if (it == indices.end()) {
        ReportSrvFailure("ImGuiManager: attempted to release an unowned SRV.\n");
    }
    srv.Free(*it);
    indices.erase(it);
}
#endif

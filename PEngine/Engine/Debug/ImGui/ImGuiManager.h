#pragma once

#include <Windows.h>
#include <d3d12.h>
#include <cstdint>
#include <vector>

// 公式ImGuiヘッダーへの依存はcppに限定する。
class SrvManager;
struct ImGuiContext;
struct ImGui_ImplDX12_InitInfo;

/// <summary>
/// ImGuiの初期化・フレーム管理・描画・終了処理を担当する。
/// SRVは既存のSrvManagerから動的に確保し、専用ヒープは生成しない。
/// USE_IMGUIが無効な構成では、公式ImGuiを使用しない空処理とする。
/// 単一ウィンドウ・単一ImGuiコンテキストでの利用を想定する。
/// </summary>
class ImGuiManager final {
public:
    /// <summary>
    /// 初期化に必要な外部リソース。ポインタはすべて非所有参照。
    /// Finalizeが完了するまで呼び出し元が有効性を保証する。
    /// </summary>
    struct InitializeInfo {
        HWND hwnd = nullptr;
        ID3D12Device* device = nullptr;
        ID3D12CommandQueue* commandQueue = nullptr;
        SrvManager* srvManager = nullptr;

        // 同時に処理するフレーム数。既存の描画構成に合わせて指定する。
        uint32_t numFramesInFlight = 0;
        DXGI_FORMAT rtvFormat = DXGI_FORMAT_UNKNOWN;
        DXGI_FORMAT dsvFormat = DXGI_FORMAT_UNKNOWN;
    };

    ImGuiManager() = default;

    // GPU待機を伴うため、破棄前に明示的にFinalizeを呼び出す。
    ~ImGuiManager();

    // コールバックがthisを参照するため、コピー・移動を禁止する。
    ImGuiManager(const ImGuiManager&) = delete;
    ImGuiManager& operator=(const ImGuiManager&) = delete;
    ImGuiManager(ImGuiManager&&) = delete;
    ImGuiManager& operator=(ImGuiManager&&) = delete;

    /// <summary>
    /// ImGuiコンテキストとWin32・DX12バックエンドを初期化する。
    /// 失敗時はfalse。USE_IMGUI無効時は何もせずtrueを返す。
    /// </summary>
    bool Initialize(const InitializeInfo& info);

    /// <summary>
    /// ImGuiフレームを開始する。前フレームのGPU利用完了を保証してから呼ぶ。
    /// </summary>
    void BeginFrame();

    /// <summary>
    /// UI構築を終了し、描画データを確定する。
    /// </summary>
    void EndFrame();

    /// <summary>
    /// 確定済み描画データをコマンドリストへ記録する。
    /// 呼び出し元が共有SRVヒープと描画先を設定しておくこと。
    /// コマンドリストの実行・Presentは行わない。
    /// </summary>
    void Draw(ID3D12GraphicsCommandList* commandList);

    /// <summary>
    /// ImGuiとバックエンドを終了し、所有するSRVを解放する。
    /// 呼び出し元がGPU完了を待機し、SrvManager等の破棄前に呼ぶ。
    /// 未初期化・終了済みの場合は何もしない。
    /// </summary>
    void Finalize();

    /// <summary>
    /// WinAppからWindowsメッセージを受け取り、Win32バックエンドへ渡す。
    /// 未初期化・無効構成の場合は0を返す。
    /// </summary>
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    /// <summary>ImGuiが利用可能な状態かを返す。無効構成ではfalse。</summary>
    bool IsInitialized() const noexcept { return isInitialized_; }

    /// <summary>ImGuiが現在所有しているSRV数を返す。</summary>
    uint32_t GetAllocatedSrvCount() const noexcept {
        return static_cast<uint32_t>(allocatedSrvIndices_.size());
    }

    /// <summary>初期化時に指定した共有SRV管理クラスと一致するかを返す。</summary>
    bool IsUsingSrvManager(const SrvManager& srvs) const noexcept {
        return isInitialized_ && srvManager_ == &srvs;
    }

    /// <summary>指定されたSRVがImGuiの所有物かを確認する。</summary>
    bool OwnsSrv(uint32_t srvIndex) const noexcept;

private:
    // フレーム処理の順序を管理する。
    enum class FrameState {
        kIdle,
        kBuilding,
        kReadyToDraw
    };

    // DX12バックエンドから呼ばれるSRV確保コールバック。
    // info->UserData経由でImGuiManager自身にアクセスする。
    static void AllocateSrv(
        ImGui_ImplDX12_InitInfo* info,
        D3D12_CPU_DESCRIPTOR_HANDLE* outCpuHandle,
        D3D12_GPU_DESCRIPTOR_HANDLE* outGpuHandle
    );

    // 所有しているSRVのCPU/GPUハンドルを検証し、共有管理へ返却する。
    static void FreeSrv(
        ImGui_ImplDX12_InitInfo* info,
        D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle,
        D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle
    );

    // 所有権：コンテキストは自クラス、SrvManagerは借用。
    ImGuiContext* context_ = nullptr;
    SrvManager* srvManager_ = nullptr;

    // TextureManager等が所有するSRVを誤って解放しないための記録。
    std::vector<uint32_t> allocatedSrvIndices_;

    // 初期化途中で失敗した場合にも安全に終了できるよう個別に管理する。
    bool isWin32Initialized_ = false;
    bool isDx12Initialized_ = false;
    bool isInitialized_ = false;
    FrameState frameState_ = FrameState::kIdle;
};

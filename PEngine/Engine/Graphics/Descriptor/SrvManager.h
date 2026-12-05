
#pragma once

#include <d3d12.h>
#include <wrl.h>

#include <cstdint>
#include <limits>
#include <vector>

// ========================================
// SRV管理クラス
// ========================================
// SRV Descriptor Heapの管理、インデックスの割り当て、
// Descriptor Handleの取得、SRVの生成を担当する。
class SrvManager {
public:

    // ========================================
    // 定数
    // ========================================

    // 無効なSRVインデックス
    static constexpr uint32_t kInvalidSrvIndex =
        (std::numeric_limits<uint32_t>::max)();

    // ========================================
    // コンストラクタ・デストラクタ
    // ========================================

    SrvManager() = default;
    ~SrvManager() = default;

    // コピー禁止
    SrvManager(const SrvManager&) = delete;
    SrvManager& operator=(const SrvManager&) = delete;

    // ========================================
    // 初期化・終了処理
    // ========================================

    // 既存のSRV Descriptor Heapを使用して初期化する。
    [[nodiscard]]
    bool Initialize(
        ID3D12Device* device,
        ID3D12DescriptorHeap* descriptorHeap
    );

    // GPU処理の完了後に呼び出す。
    void Finalize();

    // ========================================
    // SRVインデックス管理
    // ========================================

    // 既存機能が使用しているインデックスを予約する。
    [[nodiscard]]
    bool Reserve(uint32_t srvIndex);

    // 空いているSRVインデックスを割り当てる。
    // 割り当てに失敗した場合は無効値を返す。
    [[nodiscard]]
    uint32_t Allocate();

    // GPUの使用が完了した割り当てを解放する。予約枠は保持する。
    void Free(uint32_t srvIndex) noexcept;

    // 指定数のSRVを割り当て可能か確認する。
    [[nodiscard]]
    bool CanAllocate(uint32_t count = 1) const noexcept;

    // インデックスがヒープの範囲内にあるか確認する。
    [[nodiscard]]
    bool IsValidIndex(uint32_t srvIndex) const noexcept;

    // インデックスが使用・予約済みか確認する。
    [[nodiscard]]
    bool IsAllocated(uint32_t srvIndex) const noexcept;

    // ========================================
    // Descriptor Handleの取得
    // ========================================

    // CPU側のDescriptor Handleを取得する。
    [[nodiscard]]
    D3D12_CPU_DESCRIPTOR_HANDLE GetCPUHandle(
        uint32_t srvIndex
    ) const noexcept;

    // GPU側のDescriptor Handleを取得する。
    [[nodiscard]]
    D3D12_GPU_DESCRIPTOR_HANDLE GetGPUHandle(
        uint32_t srvIndex
    ) const noexcept;

    // ========================================
    // SRVの生成
    // ========================================

    // 2Dテクスチャ用のSRVを生成する。
    [[nodiscard]]
    bool CreateSRVForTexture2D(
        uint32_t srvIndex,
        ID3D12Resource* resource,
        DXGI_FORMAT format,
        uint32_t mipLevels
    );

    // StructuredBuffer用のSRVを生成する。
    [[nodiscard]]
    bool CreateSRVForStructuredBuffer(
        uint32_t srvIndex,
        ID3D12Resource* resource,
        uint32_t numElements,
        uint32_t structureByteStride
    );

    // ========================================
    // 描画時の設定
    // ========================================

    // SRV Descriptor Heapをコマンドリストに設定する。
    void PreDraw(
        ID3D12GraphicsCommandList* commandList
    ) const;

    // ========================================
    // 管理情報の取得
    // ========================================

    // SRVヒープを取得する。
    [[nodiscard]]
    ID3D12DescriptorHeap* GetDescriptorHeap() const noexcept {
        return descriptorHeap_.Get();
    }

    // Descriptorの増分サイズを取得する。
    [[nodiscard]]
    uint32_t GetDescriptorSize() const noexcept {
        return descriptorSize_;
    }

    // SRVの最大管理数を取得する。
    [[nodiscard]]
    uint32_t GetCapacity() const noexcept {
        return capacity_;
    }

    // 使用・予約済みのSRV数を取得する。
    [[nodiscard]]
    uint32_t GetUsedCount() const noexcept {
        return usedCount_;
    }

    // 空いているSRV数を取得する。
    [[nodiscard]]
    uint32_t GetAvailableCount() const noexcept {
        return capacity_ - usedCount_;
    }

    // 初期化済みか確認する。
    [[nodiscard]]
    bool IsInitialized() const noexcept {
        return isInitialized_;
    }

private:

    // ========================================
    // SRVの使用状態
    // ========================================

    enum class SlotState : uint8_t {

        // 未使用
        kFree,

        // 既存機能による予約
        kReserved,

        // SrvManagerによる割り当て
        kAllocated
    };

    // ========================================
    // DirectX12関連
    // ========================================

    // DirectX12デバイス
    Microsoft::WRL::ComPtr<ID3D12Device> device_;

    // 共有SRV Descriptor Heap
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap>
        descriptorHeap_;

    // Descriptorの増分サイズ
    uint32_t descriptorSize_ = 0;

    // ========================================
    // SRV管理情報
    // ========================================

    // SRVヒープの最大管理数
    uint32_t capacity_ = 0;

    // 使用・予約済みのSRV数
    uint32_t usedCount_ = 0;

    // 各SRVインデックスの使用状態
    std::vector<SlotState> slotStates_;

    // ========================================
    // 初期化状態
    // ========================================

    bool isInitialized_ = false;
};

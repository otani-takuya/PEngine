#include "SrvManager.h"

#include <algorithm>

bool SrvManager::Initialize(
    ID3D12Device* device,
    ID3D12DescriptorHeap* descriptorHeap
) {
    if (isInitialized_ || !device || !descriptorHeap) {
        return false;
    }

    const D3D12_DESCRIPTOR_HEAP_DESC desc = descriptorHeap->GetDesc();
    if (desc.Type != D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV ||
        (desc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE) == 0 ||
        desc.NumDescriptors == 0) {
        return false;
    }

    const uint32_t increment = device->GetDescriptorHandleIncrementSize(desc.Type);
    if (increment == 0) {
        return false;
    }

    slotStates_.assign(desc.NumDescriptors, SlotState::kFree);
    device_ = device;
    descriptorHeap_ = descriptorHeap;
    descriptorSize_ = increment;
    capacity_ = desc.NumDescriptors;
    isInitialized_ = true;
    return true;
}

void SrvManager::Finalize() {
    slotStates_.clear();
    usedCount_ = 0;
    capacity_ = 0;
    descriptorSize_ = 0;
    descriptorHeap_.Reset();
    device_.Reset();
    isInitialized_ = false;
}

bool SrvManager::Reserve(uint32_t srvIndex) {
    if (!IsValidIndex(srvIndex) || slotStates_[srvIndex] != SlotState::kFree) {
        return false;
    }
    slotStates_[srvIndex] = SlotState::kReserved;
    ++usedCount_;
    return true;
}

uint32_t SrvManager::Allocate() {
    if (!CanAllocate()) {
        return kInvalidSrvIndex;
    }

    const auto slot = std::find(slotStates_.begin(), slotStates_.end(), SlotState::kFree);
    if (slot == slotStates_.end()) {
        return kInvalidSrvIndex;
    }

    *slot = SlotState::kAllocated;
    ++usedCount_;
    return static_cast<uint32_t>(slot - slotStates_.begin());
}

void SrvManager::Free(uint32_t srvIndex) noexcept {
    if (IsValidIndex(srvIndex) && slotStates_[srvIndex] == SlotState::kAllocated) {
        slotStates_[srvIndex] = SlotState::kFree;
        --usedCount_;
    }
}

bool SrvManager::CanAllocate(uint32_t count) const noexcept {
    return isInitialized_ && count <= GetAvailableCount();
}

bool SrvManager::IsValidIndex(uint32_t srvIndex) const noexcept {
    return isInitialized_ && srvIndex < capacity_;
}

bool SrvManager::IsAllocated(uint32_t srvIndex) const noexcept {
    return IsValidIndex(srvIndex) && slotStates_[srvIndex] != SlotState::kFree;
}

D3D12_CPU_DESCRIPTOR_HANDLE SrvManager::GetCPUHandle(uint32_t srvIndex) const noexcept {
    if (!IsValidIndex(srvIndex)) {
        return {};
    }
    auto handle = descriptorHeap_->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<SIZE_T>(srvIndex) * descriptorSize_;
    return handle;
}

D3D12_GPU_DESCRIPTOR_HANDLE SrvManager::GetGPUHandle(uint32_t srvIndex) const noexcept {
    if (!IsValidIndex(srvIndex)) {
        return {};
    }
    auto handle = descriptorHeap_->GetGPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<UINT64>(srvIndex) * descriptorSize_;
    return handle;
}

bool SrvManager::CreateSRVForTexture2D(
    uint32_t srvIndex,
    ID3D12Resource* resource,
    DXGI_FORMAT format,
    uint32_t mipLevels
) {
    if (!IsAllocated(srvIndex) || !resource || format == DXGI_FORMAT_UNKNOWN ||
        mipLevels == 0) {
        return false;
    }

    const auto resourceDesc = resource->GetDesc();
    if (resourceDesc.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D ||
        resourceDesc.DepthOrArraySize != 1 || resourceDesc.SampleDesc.Count != 1 ||
        mipLevels > resourceDesc.MipLevels) {
        return false;
    }

    D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
    desc.Format = format;
    desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    desc.Texture2D.MipLevels = mipLevels;
    device_->CreateShaderResourceView(resource, &desc, GetCPUHandle(srvIndex));
    return true;
}

bool SrvManager::CreateSRVForStructuredBuffer(
    uint32_t srvIndex,
    ID3D12Resource* resource,
    uint32_t numElements,
    uint32_t structureByteStride
) {
    if (!IsAllocated(srvIndex) || !resource || numElements == 0 ||
        structureByteStride == 0 || structureByteStride % sizeof(uint32_t) != 0 ||
        structureByteStride > D3D12_REQ_MULTI_ELEMENT_STRUCTURE_SIZE_IN_BYTES) {
        return false;
    }

    const auto resourceDesc = resource->GetDesc();
    if (resourceDesc.Dimension != D3D12_RESOURCE_DIMENSION_BUFFER ||
        static_cast<UINT64>(numElements) * structureByteStride > resourceDesc.Width) {
        return false;
    }

    D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    desc.Buffer.NumElements = numElements;
    desc.Buffer.StructureByteStride = structureByteStride;
    device_->CreateShaderResourceView(resource, &desc, GetCPUHandle(srvIndex));
    return true;
}

void SrvManager::PreDraw(ID3D12GraphicsCommandList* commandList) const {
    if (isInitialized_ && commandList) {
        ID3D12DescriptorHeap* heaps[] = { descriptorHeap_.Get() };
        commandList->SetDescriptorHeaps(1, heaps);
    }
}

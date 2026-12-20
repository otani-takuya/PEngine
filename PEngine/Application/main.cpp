// ==============================
// 標準ライブラリ
// ==============================

#include <filesystem>
#include <fstream>
#include <chrono>
#include <string>
#include <format>
#include <cstdint>
#include <sstream>
#include <numbers>
#include <vector>
#include <cassert>
#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>
#include <cstdlib>

// ==============================
// Windows
// ==============================

#include <windows.h>
#include <dbghelp.h>
#include <strsafe.h>

#pragma comment(lib, "dbghelp.lib")

// ==============================
// DirectX12
// ==============================

#include <d3d12.h>
#include <dxgi1_6.h>
#include <dxgidebug.h>
#include <wrl.h>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")

// ==============================
// DXC
// ==============================

#include <dxcapi.h>

#pragma comment(lib, "dxcompiler.lib")

// ==============================
// XAudio2
// ==============================

#include <xaudio2.h>

#pragma comment(lib, "xaudio2.lib")

// ==============================
// ImGui
// ==============================

#include "Engine/Debug/ImGui/ImGuiManager.h"

// 個別のデバッグUIを構築する場合にのみ公式APIを使用する。
#ifdef USE_IMGUI
#include "../externals/imgui/imgui.h"
#endif

// ==============================
// PEngine - Math
// ==============================

#include "Matrix.h"
#include "Transform.h"

// ==============================
// PEngine - Platform
// ==============================

#include "WinApp.h"
#include "Input.h"

// ==============================
// PEngine - Graphics
// ==============================

#include "DirectXCommon.h"
#include "DebugCamera.h"
#include "GraphicsTypes.h"
#include "BufferFactory.h"
#include "Engine/Graphics/Descriptor/SrvManager.h"
#include "TextureManager.h"
#include "Engine/Graphics/Model/ModelManager.h"

// ==============================
// PEngine - Renderer
// ==============================

#include "ParticleManager.h"
#include "SpriteCommon.h"
#include "Sprite.h"
#include "Engine/Renderer/Object3d/Object3dCommon.h"
#include "Engine/Renderer/Object3d/Object3d.h"

// ==============================
// PEngine - Editor
// ==============================

#include "ParticleEditor.h"
#ifdef USE_IMGUI
#include "Editor/Texture/TextureInspector.h"
#endif

// ==============================
// PEngine - Core
// ==============================

#include "FrameRateController.h"


DebugCamera* gDebugCamera = nullptr;

const uint32_t kSubdivision = 16;
const uint32_t kVertexCount = kSubdivision * kSubdivision * 6;
const float pi = 3.1415926535f;

struct D3D12ResourceLeakChecker {
	~D3D12ResourceLeakChecker() {
		//リソースリークチェック
		Microsoft::WRL::ComPtr<IDXGIDebug1> debug;
		if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&debug)))) {
			debug->ReportLiveObjects(DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_ALL);
			debug->ReportLiveObjects(DXGI_DEBUG_APP, DXGI_DEBUG_RLO_ALL);
			debug->ReportLiveObjects(DXGI_DEBUG_D3D12, DXGI_DEBUG_RLO_ALL);
		}
	}
};

//チャンクヘッダ
struct ChunkHeader {
	char id[4];		//チャンク毎ID
	int32_t size;	//チャンクサイズ
};

//RIFFヘッダチャンク
struct RiffHeader {
	ChunkHeader chunk;	//"RIFF"
	char type[4];		//"WAVE"
};

//FMTチャンク
struct FormatChunk {
	ChunkHeader chunk;	//"fmt"
	WAVEFORMATEX fmt;	//波形フォーマット
};

//音声データ
struct SoundData {
	//波形フォーマット
	WAVEFORMATEX wfex;
	//バッファの先頭アドレス
	BYTE* pBuffer;
	//バッファのサイズ
	unsigned int bufferSize;
};


// ==============================
// ログ関連
// ==============================

void Log(const std::string& message) {
	OutputDebugStringA(message.c_str());
}

void Log(std::ostream& os, const std::string& message) {
	os << message << std::endl;
	OutputDebugStringA(message.c_str());
}


// ==============================
// 文字列変換
// ==============================

// UTF-8 → UTF-16
std::wstring ConvertString(const std::string& str) {

	if (str.empty()) {
		return {};
	}

	int sizeNeeded = MultiByteToWideChar(
		CP_UTF8,
		0,
		str.data(),
		static_cast<int>(str.size()),
		nullptr,
		0
	);

	std::wstring result(sizeNeeded, 0);

	MultiByteToWideChar(
		CP_UTF8,
		0,
		str.data(),
		static_cast<int>(str.size()),
		result.data(),
		sizeNeeded
	);

	return result;
}

// UTF-16 → UTF-8
std::string ConvertString(const std::wstring& str) {

	if (str.empty()) {
		return {};
	}

	int sizeNeeded = WideCharToMultiByte(
		CP_UTF8,
		0,
		str.data(),
		static_cast<int>(str.size()),
		nullptr,
		0,
		nullptr,
		nullptr
	);

	std::string result(sizeNeeded, 0);

	WideCharToMultiByte(
		CP_UTF8,
		0,
		str.data(),
		static_cast<int>(str.size()),
		result.data(),
		sizeNeeded,
		nullptr,
		nullptr
	);

	return result;
}

// ==============================
// クラッシュダンプ出力
// ==============================

static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception) {

	SYSTEMTIME time;
	GetLocalTime(&time);

	CreateDirectory(L"Dumps", nullptr);

	wchar_t filePath[MAX_PATH] = {};

	StringCchPrintfW(
		filePath,
		MAX_PATH,
		L"Dumps/%04d-%02d%02d-%02d%02d.dmp",
		time.wYear,
		time.wMonth,
		time.wDay,
		time.wHour,
		time.wMinute
	);

	HANDLE fileHandle = CreateFile(
		filePath,
		GENERIC_WRITE,
		FILE_SHARE_WRITE,
		nullptr,
		CREATE_ALWAYS,
		FILE_ATTRIBUTE_NORMAL,
		nullptr
	);

	MINIDUMP_EXCEPTION_INFORMATION dumpInfo{};
	dumpInfo.ThreadId = GetCurrentThreadId();
	dumpInfo.ExceptionPointers = exception;
	dumpInfo.ClientPointers = TRUE;

	MiniDumpWriteDump(
		GetCurrentProcess(),
		GetCurrentProcessId(),
		fileHandle,
		MiniDumpNormal,
		&dumpInfo,
		nullptr,
		nullptr
	);

	CloseHandle(fileHandle);

	return EXCEPTION_EXECUTE_HANDLER;

}

IDxcBlob* CompileShader(
	//CompilerするShaderファイルへのパス
	const std::wstring& filePath,
	//Compilerに使用するProfile
	const wchar_t* profile,
	//初期化で生成したもの3つ
	IDxcUtils* dxcUtils,
	IDxcCompiler3* dxcCompiler,
	IDxcIncludeHandler* includeHandler)
{
	//この中身をこの後書いていく
	//1,hlslファイルを読む
	//シェーダーをコンパイルする旨をログに出す
	Log(ConvertString(std::format(L"Begin CompileShader, path!{}, profile;{}\n", filePath, profile)));
	//hlslファイルを読む
	Microsoft::WRL::ComPtr<IDxcBlobEncoding> shaderSource;
	HRESULT hr = dxcUtils->LoadFile(
		filePath.c_str(),
		nullptr,
		&shaderSource
	);
	//エラーなら止める
	assert(SUCCEEDED(hr));
	//読み込んだファイルの内容を設定する
	DxcBuffer shaderSourceBuffer{};
	shaderSourceBuffer.Ptr = shaderSource->GetBufferPointer();
	shaderSourceBuffer.Size = shaderSource->GetBufferSize();
	shaderSourceBuffer.Encoding = DXC_CP_UTF8;

	//2,Compileする
	LPCWSTR arguments[] = {
		filePath.c_str(), //コンパイルするファイル
		L"-E", L"main", //エントリーポイント
		L"-T", profile, //コンパイルするProfile
		L"-Zi",L"-Qembed_debug", //デバッグ情報を埋め込む
		L"-Od", //最適化なし
		L"-Zpr", //行優先のメモリレイアウト
	};
	//Compileする
	Microsoft::WRL::ComPtr<IDxcResult> ShaderResult;

	hr = dxcCompiler->Compile(
		&shaderSourceBuffer,		//コンパイルするソースコード
		arguments,					//コンパイルオプション
		_countof(arguments),		//コンパイルオプションの数
		includeHandler,				//includeに対応するための設定
		IID_PPV_ARGS(&ShaderResult) //コンパイル結果
	);

	//コンパイルエラーではなくdxcが起動できないなど致命的な状況
	assert(SUCCEEDED(hr));

	//3,警告やエラーの確認
	Microsoft::WRL::ComPtr<IDxcBlobUtf8> shaderError;
	ShaderResult->GetOutput(
		DXC_OUT_ERRORS,
		IID_PPV_ARGS(&shaderError),
		nullptr
	);

	if (shaderError != nullptr && shaderError->GetStringLength() != 0)
	{
		Log(shaderError->GetStringPointer());
		//コンパイルエラーがある場合は止める
		assert(false);
	}

	//4,Compile結果を受け取って返す
	Microsoft::WRL::ComPtr<IDxcBlob> shaderBlob;
	hr = ShaderResult->GetOutput(
		DXC_OUT_OBJECT,
		IID_PPV_ARGS(&shaderBlob),
		nullptr
	);
	assert(SUCCEEDED(hr));
	//成功したログを出す
	Log(ConvertString(std::format(L"Compile Succeeded!, path!{}, profile;{}\n", filePath, profile)));
	// 一時オブジェクトはComPtrが自動解放する。
	// 戻り値は既存のCompileShader呼び出しに合わせて所有権を移す。
	return shaderBlob.Detach();


}

// DescriptorHeap生成関数
Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> CreateDescriptorHeap(
	ID3D12Device* device,
	D3D12_DESCRIPTOR_HEAP_TYPE heapType,
	UINT numDescriptors,
	bool shaderVisible
) {
	D3D12_DESCRIPTOR_HEAP_DESC descriptorHeapDesc{};

	descriptorHeapDesc.Type = heapType;
	descriptorHeapDesc.NumDescriptors = numDescriptors;

	// ShaderVisible設定
	descriptorHeapDesc.Flags =
		shaderVisible
		? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
		: D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap = nullptr;

	HRESULT hr = device->CreateDescriptorHeap(
		&descriptorHeapDesc,
		IID_PPV_ARGS(&descriptorHeap)
	);

	assert(SUCCEEDED(hr));

	return descriptorHeap;
}

Microsoft::WRL::ComPtr<ID3D12Resource> CreateDepthStencilTextureResource(
	ID3D12Device* device,
	int32_t width,
	int32_t height
)
{
	// 生成するResourceの設定
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = width; // Texture の幅
	resourceDesc.Height = height; // Textureの高さ
	resourceDesc.MipLevels = 1; // mipmapの数
	resourceDesc.DepthOrArraySize = 1; // 奥行　or 配列Textureの配列数
	resourceDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; // DepthStencilとして利用可能なフォーマット
	resourceDesc.SampleDesc.Count = 1; // サンプリングカウント。 1固定
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; // 2次元
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL; // DepthStencilとして使う通知
	// 利用するHeapの設定
	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT; // VRAM上に配置

	// 深度値のクリア設定
	D3D12_CLEAR_VALUE depthClearValue{};
	depthClearValue.DepthStencil.Depth = 1.0f; // 1.0f (最大値) でクリア
	depthClearValue.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; // フォーマット。 Resourceと合わせる

	// Resource
	Microsoft::WRL::ComPtr<ID3D12Resource> resource = nullptr;
	HRESULT hr = device->CreateCommittedResource(
		&heapProperties,					// Heapoの設定
		D3D12_HEAP_FLAG_NONE,				// Heapの特殊な設定。特になし。
		&resourceDesc,						// Resourceの設定
		D3D12_RESOURCE_STATE_DEPTH_WRITE,	//深度値を書き込む状態で開始
		&depthClearValue,					// Clear最適値
		IID_PPV_ARGS(&resource));				// 作成するResourceポインタへのポインタ 
	assert(SUCCEEDED(hr));

	return resource;
}

SoundData SoundLoadWave(const char* filename) {

	//①ファイルオープン
	//ファイル入力ストリームのインスタンス
	std::ifstream file;
	//.wavファイルをバイナリモードで開く
	file.open(filename, std::ios_base::binary);
	//ファイルオープン失敗を検出する
	assert(file.is_open());

	//②.wavデータ読み込み
	//RIFFヘッダーの読み込み
	RiffHeader riff;
	file.read((char*)&riff, sizeof(riff));
	//ファイルがRIFFかチェック
	if (strncmp(riff.chunk.id, "RIFF", 4) != 0) {
		assert(0);
	}
	//タイプがWAVEかチェック
	if (strncmp(riff.type, "WAVE", 4) != 0) {
		assert(0);
	}

	//Formatチャンクの読み込み
	FormatChunk format = {};
	//チャンクヘッダーの確認
	file.read((char*)&format, sizeof(ChunkHeader));
	if (strncmp(format.chunk.id, "fmt ", 4) != 0) {
		assert(0);
	}

	//チャンク本体の読み込み
	assert(format.chunk.size <= sizeof(format.fmt));
	file.read((char*)&format.fmt, format.chunk.size);

	//Dataチャンクの読み込み 
	ChunkHeader data;
	file.read((char*)&data, sizeof(data));
	//JUNKチャンクを検出した場合
	if (strncmp(data.id, "JUNK", 4) == 0) {
		// 読み取り位置をJUNKチャンクの終わりまで進める
		file.seekg(data.size, std::ios_base::cur);
		// 再読み込み
		file.read((char*)&data, sizeof(data));
	}

	if (strncmp(data.id, "data", 4) != 0) {
		assert(0);
	}

	// Data チャンクのデータ部 (波形データ) の読み込み 
	char* pBuffer = new char[data.size];
	file.read(pBuffer, data.size);

	char id[5] = {};
	memcpy(id, data.id, 4);
	id[4] = '\0';

	OutputDebugStringA(id);
	OutputDebugStringA("\n");

	//③ファイルクローズ
	//Wave ファイルを閉じる 
	file.close();

	//④読み込んだ音声データをreturn
	//returnする為の音声データ
	SoundData soundData = {};

	soundData.wfex = format.fmt;
	soundData.pBuffer = reinterpret_cast<BYTE*>(pBuffer);
	soundData.bufferSize = data.size;
	return soundData;
}

//音声データ解放
void SoundUnload(SoundData* soundData)
{
	// バッファのメモリを解放 
	delete[] soundData->pBuffer;
	soundData->pBuffer = 0;
	soundData->bufferSize = 0;
	soundData->wfex = {};
}

//音声再生
void SoundPlayWave(IXAudio2* xAudio2, const SoundData& soundData) {

	HRESULT result;

	// 波形フォーマットを元にSourceVoiceの生成
	IXAudio2SourceVoice* pSourceVoice = nullptr;
	result = xAudio2->CreateSourceVoice(&pSourceVoice, &soundData.wfex);
	assert(SUCCEEDED(result));

	// 再生する波形データの設定 
	XAUDIO2_BUFFER buf{};
	buf.pAudioData = soundData.pBuffer;
	buf.AudioBytes = soundData.bufferSize;
	buf.Flags = XAUDIO2_END_OF_STREAM;

	// 波形データの再生
	result = pSourceVoice->SubmitSourceBuffer(&buf);
	result = pSourceVoice->Start();
}

// ==============================
// 定数
// ==============================

const int kClientWidth = 1280;
const int kClientHeight = 720;


// ==============================
// エントリーポイント
// ==============================

int WINAPI WinMain(
	HINSTANCE hInstance,
	HINSTANCE hPrevInstance,
	LPSTR lpCmdLine,
	int nCmdShow
) {
	D3D12ResourceLeakChecker leakChecker;

	//comの初期化
	CoInitializeEx(0, COINIT_MULTITHREADED);


	// ==============================
	// クラッシュハンドラ登録
	// ==============================

	SetUnhandledExceptionFilter(ExportDump);


	// ==============================
	// ウィンドウ作成
	// ==============================

	// WinAppのインスタンスを生成
	WinApp winApp;

	// ウィンドウ初期化
	winApp.Initialize();

	// DirectX12やImGuiで使用するHWNDを取得
	HWND hwnd = winApp.GetHwnd();

	// ==============================
	// DirectX Debug Layer
	// ==============================

#ifdef _DEBUG

	Microsoft::WRL::ComPtr<ID3D12Debug1> debugController = nullptr;

	if (SUCCEEDED(
		D3D12GetDebugInterface(
			IID_PPV_ARGS(&debugController)
		)
	)) {

		debugController->EnableDebugLayer();

		debugController->SetEnableGPUBasedValidation(TRUE);
	}

#endif


	// ==============================
	// ログ初期化
	// ==============================

	std::filesystem::create_directory("logs");

	auto now = std::chrono::system_clock::now();

	auto nowSec =
		std::chrono::time_point_cast<std::chrono::seconds>(now);

	std::chrono::zoned_time localTime{
		std::chrono::current_zone(),
		nowSec
	};

	std::string logFilePath =
		"logs/" +
		std::format("{:%Y%m%d_%H%M%S}", localTime) +
		".log";

	std::ofstream logStream(logFilePath);

	Log(logStream, "Application Start");


	// ==============================
	// DXGIファクトリ生成
	// ==============================

	Microsoft::WRL::ComPtr<IDXGIFactory7> factory = nullptr;

	HRESULT hr = CreateDXGIFactory(
		IID_PPV_ARGS(&factory)
	);

	assert(SUCCEEDED(hr));


	// ==============================
	// GPUアダプタ取得
	// ==============================

	Microsoft::WRL::ComPtr<IDXGIAdapter4> adapter = nullptr;

	for (
		UINT i = 0;
		factory->EnumAdapterByGpuPreference(
			i,
			DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
			IID_PPV_ARGS(&adapter)
		) != DXGI_ERROR_NOT_FOUND;
		++i
		) {

		DXGI_ADAPTER_DESC3 desc{};

		adapter->GetDesc3(&desc);

		if (!(desc.Flags & DXGI_ADAPTER_FLAG3_SOFTWARE)) {

			Log(
				logStream,
				ConvertString(
					std::format(
						L"Use Adapter : {}",
						desc.Description
					)
				)
			);

			break;
		}

		adapter = nullptr;
	}

	assert(adapter != nullptr);

	// ==============================
	// DXC初期化
	// ==============================

	Microsoft::WRL::ComPtr<IDxcUtils> dxcUtilsOwner;
	IDxcUtils* dxcUtils = nullptr; // 非所有参照。所有権はdxcUtilsOwnerが管理
	Microsoft::WRL::ComPtr<IDxcCompiler3> dxcCompilerOwner;
	IDxcCompiler3* dxcCompiler = nullptr; // 非所有参照。所有権はdxcCompilerOwnerが管理

	hr = DxcCreateInstance(
		CLSID_DxcUtils,
		IID_PPV_ARGS(&dxcUtilsOwner)
	);
	assert(SUCCEEDED(hr));
	dxcUtils = dxcUtilsOwner.Get();

	hr = DxcCreateInstance(
		CLSID_DxcCompiler,
		IID_PPV_ARGS(&dxcCompilerOwner)
	);
	assert(SUCCEEDED(hr));
	dxcCompiler = dxcCompilerOwner.Get();

	//現時点でincludeはしないが、includeに対応するための設定を行っておく
	Microsoft::WRL::ComPtr<IDxcIncludeHandler> dxcIncludeHandler = nullptr;

	hr = dxcUtils->CreateDefaultIncludeHandler(
		&dxcIncludeHandler
	);
	assert(SUCCEEDED(hr));


	// ==============================
	// D3D12デバイス生成
	// ==============================

	Microsoft::WRL::ComPtr<ID3D12Device> device = nullptr;

	D3D_FEATURE_LEVEL featureLevels[] = {
		D3D_FEATURE_LEVEL_12_2,
		D3D_FEATURE_LEVEL_12_1,
		D3D_FEATURE_LEVEL_12_0
	};

	const char* featureLevelStrings[] = {
		"12.2",
		"12.1",
		"12.0"
	};

	for (size_t i = 0; i < _countof(featureLevels); ++i) {

		hr = D3D12CreateDevice(
			adapter.Get(),
			featureLevels[i],
			IID_PPV_ARGS(&device)
		);

		if (SUCCEEDED(hr)) {

			Log(
				logStream,
				std::format(
					"Feature Level {} supported",
					featureLevelStrings[i]
				)
			);

			break;
		}
	}

	assert(device != nullptr);


	// DepthstencilTextureをウィンドウのサイズで作成
	Microsoft::WRL::ComPtr<ID3D12Resource> depthStencilResource
		= CreateDepthStencilTextureResource(device.Get(), kClientWidth, kClientHeight);


	// ==========================================
	// PSO作成に必要なもの
	// ==========================================

	// RootSignature作成
	D3D12_ROOT_SIGNATURE_DESC descriptionRootSignature{};
	descriptionRootSignature.Flags =
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	D3D12_DESCRIPTOR_RANGE descriptorRange[1] = {};
	descriptorRange[0].BaseShaderRegister = 0;	//0から始まる
	descriptorRange[0].NumDescriptors = 1;		//1個
	descriptorRange[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;	//SRV
	descriptorRange[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND; //offsetは自動で計算


	D3D12_STATIC_SAMPLER_DESC staticSamplers[1] = {};
	staticSamplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;			//バイリニアフィルタ
	staticSamplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;		// 0～1の範囲外をリピート
	staticSamplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;		// 比較しない
	staticSamplers[0].MaxLOD = D3D12_FLOAT32_MAX;						// ありったけのMipmapを使う
	staticSamplers[0].ShaderRegister = 0;								// レジスタ番号0を使う
	staticSamplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL; // PixelShaderで使う
	descriptionRootSignature.pStaticSamplers = staticSamplers;
	descriptionRootSignature.NumStaticSamplers = _countof(staticSamplers);


	//RootParameterを作成。複数設定できるので配列にする。今回は結果一つだけなので長さ１の配列
	D3D12_ROOT_PARAMETER rootParameters[4] = {};
	rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;		// CVBを使う。b0のbと一致する
	rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;		// PixelShaderで使う
	rootParameters[0].Descriptor.ShaderRegister = 0;						// レジスタ番号0。b0のbと一致する。もしb11と紐づけたいなら11となる

	rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;		// CVBを使う。b1のbと一致する
	rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;	// VertexShaderで使う
	rootParameters[1].Descriptor.ShaderRegister = 1;						// レジスタ番号1。b1のbと一致する。もしb11と紐づけたいなら11となる

	rootParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;	// ディスクリプタテーブルを使う
	rootParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;		// PixelShaderで使う
	rootParameters[2].DescriptorTable.pDescriptorRanges = descriptorRange;	// ディスクリプタ範囲
	rootParameters[2].DescriptorTable.NumDescriptorRanges = _countof(descriptorRange);	// ディスクリプタ範囲の数

	rootParameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;		// CVBを使う。
	rootParameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;		// PixelShaderで使う
	rootParameters[3].Descriptor.ShaderRegister = 1;						// レジスタ番号1。

	descriptionRootSignature.pParameters = rootParameters;					// ルートパラメータの配列
	descriptionRootSignature.NumParameters = _countof(rootParameters);		// ルートパラメータの数

	// シリアライズしてバイナリにする
	Microsoft::WRL::ComPtr<ID3DBlob> signatureBlobOwner;
	Microsoft::WRL::ComPtr<ID3DBlob> errorBlobOwner;
	ID3DBlob* signatureBlob = nullptr;
	ID3DBlob* errorBlob = nullptr;
	hr = D3D12SerializeRootSignature(&descriptionRootSignature,
		D3D_ROOT_SIGNATURE_VERSION_1, &signatureBlobOwner, &errorBlobOwner);
	signatureBlob = signatureBlobOwner.Get();
	errorBlob = errorBlobOwner.Get();
	if (FAILED(hr)) {
		if (errorBlob) { Log(reinterpret_cast<char*>(errorBlob->GetBufferPointer())); }
		assert(false);
	}
	// バイナリを元に生成
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature = nullptr;
	hr = device->CreateRootSignature(0,
		signatureBlob->GetBufferPointer(), signatureBlob->GetBufferSize(),
		IID_PPV_ARGS(&rootSignature));
	assert(SUCCEEDED(hr));


	// ==========================================
	// Suzanne用RootSignature
	// TextureとSamplerを使わない
	// ==========================================
	D3D12_ROOT_PARAMETER rootParametersSuzanne[3]{};

	// Material : b0 / PixelShader
	rootParametersSuzanne[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParametersSuzanne[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParametersSuzanne[0].Descriptor.ShaderRegister = 0;

	// TransformationMatrix : b1 / VertexShader
	rootParametersSuzanne[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParametersSuzanne[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
	rootParametersSuzanne[1].Descriptor.ShaderRegister = 1;

	// DirectionalLight : b1 / PixelShader
	rootParametersSuzanne[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParametersSuzanne[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParametersSuzanne[2].Descriptor.ShaderRegister = 1;

	D3D12_ROOT_SIGNATURE_DESC descriptionRootSignatureSuzanne{};
	descriptionRootSignatureSuzanne.Flags =
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
	descriptionRootSignatureSuzanne.pParameters = rootParametersSuzanne;
	descriptionRootSignatureSuzanne.NumParameters = _countof(rootParametersSuzanne);

	Microsoft::WRL::ComPtr<ID3DBlob> signatureBlobSuzanne = nullptr;
	Microsoft::WRL::ComPtr<ID3DBlob> errorBlobSuzanne = nullptr;

	hr = D3D12SerializeRootSignature(
		&descriptionRootSignatureSuzanne,
		D3D_ROOT_SIGNATURE_VERSION_1,
		&signatureBlobSuzanne,
		&errorBlobSuzanne
	);

	if (FAILED(hr)) {
		if (errorBlobSuzanne) {
			Log(reinterpret_cast<char*>(errorBlobSuzanne->GetBufferPointer()));
		}
		assert(false);
	}

	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignatureSuzanne = nullptr;
	hr = device->CreateRootSignature(
		0,
		signatureBlobSuzanne->GetBufferPointer(),
		signatureBlobSuzanne->GetBufferSize(),
		IID_PPV_ARGS(&rootSignatureSuzanne)
	);
	assert(SUCCEEDED(hr));


	// ==========================================
	// Particle用RootSignature
	// ==========================================

	// Instancing用StructuredBufferのSRV
	D3D12_DESCRIPTOR_RANGE descriptorRangeParticleInstancing[1]{};

	descriptorRangeParticleInstancing[0].BaseShaderRegister = 0;
	descriptorRangeParticleInstancing[0].NumDescriptors = 1;
	descriptorRangeParticleInstancing[0].RangeType =
		D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descriptorRangeParticleInstancing[0].OffsetInDescriptorsFromTableStart =
		D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	// Texture用SRV
	D3D12_DESCRIPTOR_RANGE descriptorRangeParticleTexture[1]{};

	descriptorRangeParticleTexture[0].BaseShaderRegister = 0;
	descriptorRangeParticleTexture[0].NumDescriptors = 1;
	descriptorRangeParticleTexture[0].RangeType =
		D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descriptorRangeParticleTexture[0].OffsetInDescriptorsFromTableStart =
		D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	// RootParameter
	D3D12_ROOT_PARAMETER rootParametersParticle[3]{};

	// [0] Material : b0 / PixelShader
	rootParametersParticle[0].ParameterType =
		D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParametersParticle[0].ShaderVisibility =
		D3D12_SHADER_VISIBILITY_PIXEL;
	rootParametersParticle[0].Descriptor.ShaderRegister = 0;

	// [1] Instancing : t0 / VertexShader
	rootParametersParticle[1].ParameterType =
		D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParametersParticle[1].ShaderVisibility =
		D3D12_SHADER_VISIBILITY_VERTEX;
	rootParametersParticle[1].DescriptorTable.pDescriptorRanges =
		descriptorRangeParticleInstancing;
	rootParametersParticle[1].DescriptorTable.NumDescriptorRanges =
		_countof(descriptorRangeParticleInstancing);

	// [2] Texture : t0 / PixelShader
	rootParametersParticle[2].ParameterType =
		D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParametersParticle[2].ShaderVisibility =
		D3D12_SHADER_VISIBILITY_PIXEL;
	rootParametersParticle[2].DescriptorTable.pDescriptorRanges =
		descriptorRangeParticleTexture;
	rootParametersParticle[2].DescriptorTable.NumDescriptorRanges =
		_countof(descriptorRangeParticleTexture);

	// RootSignature設定
	D3D12_ROOT_SIGNATURE_DESC descriptionRootSignatureParticle{};

	descriptionRootSignatureParticle.Flags =
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	descriptionRootSignatureParticle.pParameters =
		rootParametersParticle;

	descriptionRootSignatureParticle.NumParameters =
		_countof(rootParametersParticle);

	// Samplerは既存のObject3dと同じ設定
	descriptionRootSignatureParticle.pStaticSamplers =
		staticSamplers;

	descriptionRootSignatureParticle.NumStaticSamplers =
		_countof(staticSamplers);

	// シリアライズ
	Microsoft::WRL::ComPtr<ID3DBlob> signatureBlobParticle = nullptr;
	Microsoft::WRL::ComPtr<ID3DBlob> errorBlobParticle = nullptr;

	hr = D3D12SerializeRootSignature(
		&descriptionRootSignatureParticle,
		D3D_ROOT_SIGNATURE_VERSION_1,
		&signatureBlobParticle,
		&errorBlobParticle
	);

	if (FAILED(hr)) {
		if (errorBlobParticle) {
			Log(reinterpret_cast<char*>(
				errorBlobParticle->GetBufferPointer()));
		}
		assert(false);
	}

	// RootSignature生成
	Microsoft::WRL::ComPtr<ID3D12RootSignature>
		rootSignatureParticle = nullptr;

	hr = device->CreateRootSignature(
		0,
		signatureBlobParticle->GetBufferPointer(),
		signatureBlobParticle->GetBufferSize(),
		IID_PPV_ARGS(&rootSignatureParticle)
	);

	assert(SUCCEEDED(hr));


	//InputLayout
	D3D12_INPUT_ELEMENT_DESC inputElementDescs[3] = {};
	inputElementDescs[0].SemanticName = "POSITION";
	inputElementDescs[0].SemanticIndex = 0;
	inputElementDescs[0].Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
	inputElementDescs[0].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;

	inputElementDescs[1].SemanticName = "TEXCOORD";
	inputElementDescs[1].SemanticIndex = 0;
	inputElementDescs[1].Format = DXGI_FORMAT_R32G32_FLOAT;
	inputElementDescs[1].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;

	inputElementDescs[2].SemanticName = "NORMAL";
	inputElementDescs[2].SemanticIndex = 0;
	inputElementDescs[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	inputElementDescs[2].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;

	D3D12_INPUT_LAYOUT_DESC inputLayoutDesc{};
	inputLayoutDesc.pInputElementDescs = inputElementDescs;
	inputLayoutDesc.NumElements = _countof(inputElementDescs);


	// ==========================================
	// Suzanne用InputLayout（POSITION・NORMALのみ）
	// ==========================================
	D3D12_INPUT_ELEMENT_DESC inputElementDescsSuzanne[2]{};

	inputElementDescsSuzanne[0].SemanticName = "POSITION";
	inputElementDescsSuzanne[0].SemanticIndex = 0;
	inputElementDescsSuzanne[0].Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
	inputElementDescsSuzanne[0].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;

	inputElementDescsSuzanne[1].SemanticName = "NORMAL";
	inputElementDescsSuzanne[1].SemanticIndex = 0;
	inputElementDescsSuzanne[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	inputElementDescsSuzanne[1].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;

	D3D12_INPUT_LAYOUT_DESC inputLayoutDescSuzanne{};
	inputLayoutDescSuzanne.pInputElementDescs = inputElementDescsSuzanne;
	inputLayoutDescSuzanne.NumElements = _countof(inputElementDescsSuzanne);


	//BlendState
	D3D12_BLEND_DESC blendDesc{};
	//すべての色要素を書き込む
	blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
	blendDesc.RenderTarget[0].BlendEnable = TRUE;

	blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_ZERO;
	blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_SRC_COLOR;
	blendDesc.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
	blendDesc.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ZERO;

	//RasterizerState
	D3D12_RASTERIZER_DESC rasterizerDesc{};
	//裏面(時計回り)を表示しない
	rasterizerDesc.CullMode = D3D12_CULL_MODE_BACK;
	//塗りつぶす
	rasterizerDesc.FillMode = D3D12_FILL_MODE_SOLID;


	//ShaderをCompile
	Microsoft::WRL::ComPtr<IDxcBlob> vertexShaderBlob = CompileShader(L"Shaders/Object3D/Object3d.VS.hlsl",
		L"vs_6_0", dxcUtils, dxcCompiler, dxcIncludeHandler.Get());

	assert(vertexShaderBlob != nullptr);

	Microsoft::WRL::ComPtr<IDxcBlob> pixelShaderBlob = CompileShader(L"Shaders/Object3D/Object3d.PS.hlsl",
		L"ps_6_0", dxcUtils, dxcCompiler, dxcIncludeHandler.Get());

	assert(pixelShaderBlob != nullptr);


	// ==========================================
	// Suzanne用ShaderをCompile
	// ==========================================
	Microsoft::WRL::ComPtr<IDxcBlob> vertexShaderBlobSuzanne =
		CompileShader(
			L"Shaders/Samples/Suzanne.VS.hlsl",
			L"vs_6_0",
			dxcUtils,
			dxcCompiler,
			dxcIncludeHandler.Get()
		);
	assert(vertexShaderBlobSuzanne != nullptr);

	Microsoft::WRL::ComPtr<IDxcBlob> pixelShaderBlobSuzanne =
		CompileShader(
			L"Shaders/Samples/Suzanne.PS.hlsl",
			L"ps_6_0",
			dxcUtils,
			dxcCompiler,
			dxcIncludeHandler.Get()
		);
	assert(pixelShaderBlobSuzanne != nullptr);


	// ==========================================
	// Particle用ShaderをCompile
	// ==========================================

	Microsoft::WRL::ComPtr<IDxcBlob> vertexShaderBlobParticle =
		CompileShader(
			L"Shaders/Particle/Particle.VS.hlsl",
			L"vs_6_0",
			dxcUtils,
			dxcCompiler,
			dxcIncludeHandler.Get()
		);

	assert(vertexShaderBlobParticle != nullptr);

	Microsoft::WRL::ComPtr<IDxcBlob> pixelShaderBlobParticle =
		CompileShader(
			L"Shaders/Particle/Particle.PS.hlsl",
			L"ps_6_0",
			dxcUtils,
			dxcCompiler,
			dxcIncludeHandler.Get()
		);

	assert(pixelShaderBlobParticle != nullptr);


	//PSOの生成
	D3D12_GRAPHICS_PIPELINE_STATE_DESC graphicsPipelineStateDesc{};
	graphicsPipelineStateDesc.pRootSignature = rootSignature.Get();// RootSignature
	graphicsPipelineStateDesc.InputLayout = inputLayoutDesc;// InputLayout
	graphicsPipelineStateDesc.VS = { vertexShaderBlob->GetBufferPointer(), vertexShaderBlob->GetBufferSize() };// VertexShader
	graphicsPipelineStateDesc.PS = { pixelShaderBlob->GetBufferPointer(), pixelShaderBlob->GetBufferSize() };// PixelShader
	graphicsPipelineStateDesc.BlendState = blendDesc;// BlendState
	graphicsPipelineStateDesc.RasterizerState = rasterizerDesc;// RasterizerState
	//書き込むRTVの情報
	graphicsPipelineStateDesc.NumRenderTargets = 1;
	graphicsPipelineStateDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	// 利用するトポロジ (形状)のタイプ。 三角形
	graphicsPipelineStateDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	// どのように画面に色を打ち込むかの設定 (気にしなくて良い) 
	graphicsPipelineStateDesc.SampleDesc.Count = 1;
	graphicsPipelineStateDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;
	// 実際に生成
	Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsPipelineStateOwner;
	ID3D12PipelineState* graphicsPipelineState = nullptr; // 非所有参照。所有権はgraphicsPipelineStateOwnerが管理


	//DepthStencil用のPSOも生成する。
	D3D12_DEPTH_STENCIL_DESC depthStencilDesc{};
	//Depthの機能を有効化する
	depthStencilDesc.DepthEnable = true;
	//書き込みします
	depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
	//比較関数はLessEqual。近いものほど前に表示される
	depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;

	// ========================================
	// 入力処理の初期化
	// ========================================

	Input* input = new Input();

	// WinAppのアドレスを渡して初期化
	input->Initialize(&winApp);


	//==============================
	// 球生成用
	//==============================

	// VertexResourceの生成
	// 球専用の頂点リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResourceSphere =
		BufferFactory::CreateBufferResource(
			device.Get(),
			sizeof(VertexData) * kVertexCount
		);

	// ==============================
	// ModelManagerで起動時にモデルを一括ロードする
	// ==============================
	ModelManager modelManager;
	if (!modelManager.Initialize(device.Get())) {
		Log(logStream, "[ModelManager] Initialization failed.\n");
		return -1;
	}
	const auto loadModel = [&](const std::string& path,
		Model::BufferLayout layout = Model::BufferLayout::kFlat) {
			const ModelHandle handle = modelManager.Load(path, layout);
			if (!IsValidModelHandle(handle)) {
				Log(logStream, "[ModelManager] Failed to load: " + path + "\n");
			}
			return handle;
		};

	const ModelHandle modelHandlePlane = loadModel("resources/plane.obj");
	const ModelHandle modelHandleTeapot = loadModel("resources/teapot.obj");
	const ModelHandle modelHandleBlock = loadModel("resources/block.obj");
	const ModelHandle modelHandleBunny = loadModel("resources/bunny.obj");
	const ModelHandle modelHandleFence = loadModel("resources/fence.obj");
	const ModelHandle modelHandleMultiMesh = loadModel("resources/multiMesh.obj", Model::BufferLayout::kPerMesh);
	const ModelHandle modelHandleMultiMaterial = loadModel("resources/multiMaterial.obj", Model::BufferLayout::kPerMesh);
	const ModelHandle modelHandleSuzanne = loadModel("resources/suzanne.obj", Model::BufferLayout::kNoUV);

	const ModelHandle requiredModels[] = {
		modelHandlePlane, modelHandleTeapot, modelHandleBlock, modelHandleBunny,
		modelHandleFence, modelHandleMultiMesh, modelHandleMultiMaterial, modelHandleSuzanne
	};
	if (!std::all_of(std::begin(requiredModels), std::end(requiredModels),
		IsValidModelHandle)) {
		return -1;
	}

	// 同じOBJを別表記で要求してもModelとGPU頂点バッファを再利用する。
	const size_t modelCountBefore = modelManager.GetModelCount();
	const ModelHandle sharedTeapotHandle = modelManager.Load("resources/./teapot.obj");
	const bool modelCachePassed = sharedTeapotHandle == modelHandleTeapot &&
		modelManager.GetModel(sharedTeapotHandle) == modelManager.GetModel(modelHandleTeapot) &&
		modelManager.GetModelCount() == modelCountBefore;
	if (!modelCachePassed) {
		Log(logStream, "[ModelManager] Cache test FAILED.\n");
		return -1;
	}
	Log(logStream, std::format("[ModelManager] Cache test PASSED. Cached models: {}\n",
		modelManager.GetModelCount()));
	modelManager.FinishLoading();

	// テクスチャ登録とParticle用の参照。ModelManagerが所有する。
	Model& modelPlane = *modelManager.GetModel(modelHandlePlane);
	Model& modelTeapot = *modelManager.GetModel(modelHandleTeapot);
	Model& modelBlock = *modelManager.GetModel(modelHandleBlock);
	Model& modelBunny = *modelManager.GetModel(modelHandleBunny);
	Model& modelFence = *modelManager.GetModel(modelHandleFence);
	Model& modelMultiMesh = *modelManager.GetModel(modelHandleMultiMesh);
	Model& modelMultiMaterial = *modelManager.GetModel(modelHandleMultiMaterial);

	// 既存のマテリアル・Mesh参照処理との互換用。所有者はModel。
	const ModelData& modelDataPlane = modelPlane.GetData();
	const ModelData& modelDataTeapot = modelTeapot.GetData();
	const ModelData& modelDataBlock = modelBlock.GetData();
	const ModelData& modelDataBunny = modelBunny.GetData();
	const ModelData& modelDataFence = modelFence.GetData();
	const ModelData& modelDataMultiMesh = modelMultiMesh.GetData();
	const ModelData& modelDataMultiMaterial = modelMultiMaterial.GetData();
	if (modelDataMultiMaterial.materials.empty()) {
		Log(logStream, "[Model] multiMaterial.obj has no materials.\n");
		return -1;
	}

	// ==============================
	// Sphere用WVP Resource
	// ==============================
	Microsoft::WRL::ComPtr<ID3D12Resource> wvpResourceSphere =
		BufferFactory::CreateBufferResource(
			device.Get(),
			sizeof(TransformationMatrix)
		);

	//平行光源用のResourceの生成
	Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource = BufferFactory::CreateBufferResource(device.Get(), sizeof(DirectionalLight));

	DirectionalLight* directionalLightData = nullptr;

	// DepthStencil用のPSOの生成
	graphicsPipelineStateDesc.DepthStencilState = depthStencilDesc;
	graphicsPipelineStateDesc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;

	hr = device->CreateGraphicsPipelineState(&graphicsPipelineStateDesc,
		IID_PPV_ARGS(&graphicsPipelineStateOwner));
	assert(SUCCEEDED(hr));
	graphicsPipelineState = graphicsPipelineStateOwner.Get();


	// ==========================================
	// Particle用GraphicsPipelineState
	// ==========================================

	D3D12_GRAPHICS_PIPELINE_STATE_DESC
		graphicsPipelineStateDescParticle{};

	// RootSignature
	graphicsPipelineStateDescParticle.pRootSignature =
		rootSignatureParticle.Get();

	// InputLayout
	graphicsPipelineStateDescParticle.InputLayout =
		inputLayoutDesc;

	// VertexShader
	graphicsPipelineStateDescParticle.VS = {
		vertexShaderBlobParticle->GetBufferPointer(),
		vertexShaderBlobParticle->GetBufferSize()
	};

	// PixelShader
	graphicsPipelineStateDescParticle.PS = {
		pixelShaderBlobParticle->GetBufferPointer(),
		pixelShaderBlobParticle->GetBufferSize()
	};

	// ==========================================
	// BlendState
	// ==========================================

	D3D12_BLEND_DESC blendDescParticle{};

	blendDescParticle.RenderTarget[0].RenderTargetWriteMask =
		D3D12_COLOR_WRITE_ENABLE_ALL;

	blendDescParticle.RenderTarget[0].BlendEnable = TRUE;

	// 通常のアルファブレンド
	blendDescParticle.RenderTarget[0].SrcBlend =
		D3D12_BLEND_SRC_ALPHA;

	blendDescParticle.RenderTarget[0].DestBlend =
		D3D12_BLEND_INV_SRC_ALPHA;

	blendDescParticle.RenderTarget[0].BlendOp =
		D3D12_BLEND_OP_ADD;

	blendDescParticle.RenderTarget[0].SrcBlendAlpha =
		D3D12_BLEND_ONE;

	blendDescParticle.RenderTarget[0].DestBlendAlpha =
		D3D12_BLEND_INV_SRC_ALPHA;

	blendDescParticle.RenderTarget[0].BlendOpAlpha =
		D3D12_BLEND_OP_ADD;

	graphicsPipelineStateDescParticle.BlendState =
		blendDescParticle;

	// ==========================================
	// RasterizerState
	// ==========================================

	D3D12_RASTERIZER_DESC rasterizerDescParticle =
		rasterizerDesc;

	// 両面描画
	rasterizerDescParticle.CullMode =
		D3D12_CULL_MODE_NONE;

	graphicsPipelineStateDescParticle.RasterizerState =
		rasterizerDescParticle;

	// ==========================================
	// DepthStencilState
	// ==========================================

	D3D12_DEPTH_STENCIL_DESC depthStencilDescParticle =
		depthStencilDesc;

	// 深度テストは有効
	depthStencilDescParticle.DepthEnable = TRUE;

	// 半透明描画を想定して深度書き込みは無効
	depthStencilDescParticle.DepthWriteMask =
		D3D12_DEPTH_WRITE_MASK_ZERO;

	graphicsPipelineStateDescParticle.DepthStencilState =
		depthStencilDescParticle;

	// ==========================================
	// RenderTarget
	// ==========================================

	graphicsPipelineStateDescParticle.NumRenderTargets = 1;

	graphicsPipelineStateDescParticle.RTVFormats[0] =
		DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

	graphicsPipelineStateDescParticle.DSVFormat =
		DXGI_FORMAT_D24_UNORM_S8_UINT;

	// 三角形描画
	graphicsPipelineStateDescParticle.PrimitiveTopologyType =
		D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

	// Sample設定
	graphicsPipelineStateDescParticle.SampleDesc.Count = 1;

	graphicsPipelineStateDescParticle.SampleMask =
		D3D12_DEFAULT_SAMPLE_MASK;

	// ==========================================
	// PSO生成
	// ==========================================

	Microsoft::WRL::ComPtr<ID3D12PipelineState>
		graphicsPipelineStateParticle = nullptr;

	hr = device->CreateGraphicsPipelineState(
		&graphicsPipelineStateDescParticle,
		IID_PPV_ARGS(&graphicsPipelineStateParticle)
	);

	assert(SUCCEEDED(hr));

	// ========================================
	// SpriteCommonの初期化
	// ========================================
	SpriteCommon spriteCommon;

	bool spriteCommonInitialized = spriteCommon.Initialize(
		rootSignature.Get(),
		graphicsPipelineState
	);

	assert(spriteCommonInitialized);



	// ==========================================
	// Suzanne用PipelineState
	// ==========================================
	D3D12_GRAPHICS_PIPELINE_STATE_DESC graphicsPipelineStateDescSuzanne{};
	graphicsPipelineStateDescSuzanne.pRootSignature = rootSignatureSuzanne.Get();
	graphicsPipelineStateDescSuzanne.InputLayout = inputLayoutDescSuzanne;
	graphicsPipelineStateDescSuzanne.VS = {
		vertexShaderBlobSuzanne->GetBufferPointer(),
		vertexShaderBlobSuzanne->GetBufferSize()
	};
	graphicsPipelineStateDescSuzanne.PS = {
		pixelShaderBlobSuzanne->GetBufferPointer(),
		pixelShaderBlobSuzanne->GetBufferSize()
	};
	graphicsPipelineStateDescSuzanne.BlendState = blendDesc;
	graphicsPipelineStateDescSuzanne.RasterizerState = rasterizerDesc;
	graphicsPipelineStateDescSuzanne.DepthStencilState = depthStencilDesc;
	graphicsPipelineStateDescSuzanne.NumRenderTargets = 1;
	graphicsPipelineStateDescSuzanne.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	graphicsPipelineStateDescSuzanne.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
	graphicsPipelineStateDescSuzanne.PrimitiveTopologyType =
		D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	graphicsPipelineStateDescSuzanne.SampleDesc.Count = 1;
	graphicsPipelineStateDescSuzanne.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

	Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsPipelineStateSuzanne = nullptr;
	hr = device->CreateGraphicsPipelineState(
		&graphicsPipelineStateDescSuzanne,
		IID_PPV_ARGS(&graphicsPipelineStateSuzanne)
	);
	assert(SUCCEEDED(hr));

	// 既存の通常3D・UVなし3Dパイプラインを共通化する。
	Object3dCommon object3dCommon;
	if (!object3dCommon.Initialize(
		rootSignature.Get(),
		graphicsPipelineState,
		rootSignatureSuzanne.Get(),
		graphicsPipelineStateSuzanne.Get()
	)) {
		Log(logStream, "[Object3dCommon] Initialization failed.\n");
		return -1;
	}

	// ==========================================
	// MaterialResourceの生成
	// ==========================================
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource =
		BufferFactory::CreateBufferResource(device.Get(), sizeof(Material));
	// Materialデータを書き込む
	Material* materialData = nullptr;
	TransformationMatrix* wvpDataSphere = nullptr;

	materialResource->Map(0, nullptr, reinterpret_cast<void**>(&materialData));

	// 色設定
	// ImGuiで操作する色
	Vector4 materialColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	// 初期値を書き込む
	materialData->color = materialColor;
	materialData->lightingType =
		static_cast<int32_t>(LightingType::kNone);
	materialData->uvTransform = Matrix::MakeIdentity4x4();

	// Suzanne専用色はImGuiから操作する。MaterialのCBVはObject3dが所有。
	Vector4 suzanneColor = { 1.0f, 1.0f, 1.0f, 1.0f };

	// ParticleはPlaneの共有頂点バッファを利用する。
	const auto& vertexBufferViewPlane = modelPlane.GetVertexBufferView();
	// ==============================
	// 球用頂点バッファビュー
	// ==============================
	D3D12_VERTEX_BUFFER_VIEW vertexBufferViewSphere{};
	vertexBufferViewSphere.BufferLocation =
		vertexResourceSphere->GetGPUVirtualAddress();
	vertexBufferViewSphere.SizeInBytes =
		sizeof(VertexData) * kVertexCount;
	vertexBufferViewSphere.StrideInBytes =
		sizeof(VertexData);

	// Sphere用WVP
	wvpResourceSphere->Map(
		0,
		nullptr,
		reinterpret_cast<void**>(&wvpDataSphere)
	);
	directionalLightResource->Map(
		0,
		nullptr,
		reinterpret_cast<void**>(&directionalLightData)
	);

	wvpDataSphere->WVP = Matrix::MakeIdentity4x4();
	wvpDataSphere->World = Matrix::MakeIdentity4x4();
	// ライトの初期値
	directionalLightData->color = { 1.0f,1.0f,1.0f,1.0f };
	directionalLightData->direction = { 0.0f,-1.0f,0.0f };
	directionalLightData->intensity = 1.0f;

	// ==============================
	// 球頂点データ
	// ==============================
	VertexData* vertexDataSphere = nullptr;

	vertexResourceSphere->Map(
		0,
		nullptr,
		reinterpret_cast<void**>(&vertexDataSphere)
	);

	// ==============================
	// 球生成
	// ==============================
	for (uint32_t latIndex = 0;
		latIndex < kSubdivision;
		++latIndex)
	{
		float lat0 =
			-pi / 2.0f +
			(pi / kSubdivision) * latIndex;

		float lat1 =
			-pi / 2.0f +
			(pi / kSubdivision) * (latIndex + 1);

		for (uint32_t lonIndex = 0;
			lonIndex < kSubdivision;
			++lonIndex)
		{
			float lon0 =
				(2.0f * pi / kSubdivision) *
				lonIndex;

			float lon1 =
				(2.0f * pi / kSubdivision) *
				(lonIndex + 1);

			uint32_t start =
				(latIndex * kSubdivision + lonIndex) * 6;

			// a
			vertexDataSphere[start + 0].position = {
				cosf(lat0) * cosf(lon0),
				sinf(lat0),
				cosf(lat0) * sinf(lon0),
				1.0f
			};

			vertexDataSphere[start + 0].texcoord = {
				float(lonIndex) / kSubdivision,
				1.0f - float(latIndex) / kSubdivision
			};

			// b
			vertexDataSphere[start + 1].position = {
				cosf(lat1) * cosf(lon0),
				sinf(lat1),
				cosf(lat1) * sinf(lon0),
				1.0f
			};

			vertexDataSphere[start + 1].texcoord = {
				float(lonIndex) / kSubdivision,
				1.0f - float(latIndex + 1) / kSubdivision
			};

			// c
			vertexDataSphere[start + 2].position = {
				cosf(lat0) * cosf(lon1),
				sinf(lat0),
				cosf(lat0) * sinf(lon1),
				1.0f
			};

			vertexDataSphere[start + 2].texcoord = {
				float(lonIndex + 1) / kSubdivision,
				1.0f - float(latIndex) / kSubdivision
			};

			// d
			vertexDataSphere[start + 3].position = {
				cosf(lat0) * cosf(lon1),
				sinf(lat0),
				cosf(lat0) * sinf(lon1),
				1.0f
			};

			vertexDataSphere[start + 3].texcoord = {
				float(lonIndex + 1) / kSubdivision,
				1.0f - float(latIndex) / kSubdivision
			};

			vertexDataSphere[start + 4].position = {
				cosf(lat1) * cosf(lon0),
				sinf(lat1),
				cosf(lat1) * sinf(lon0),
				1.0f
			};

			vertexDataSphere[start + 4].texcoord = {
				float(lonIndex) / kSubdivision,
				1.0f - float(latIndex + 1) / kSubdivision
			};

			vertexDataSphere[start + 5].position = {
				cosf(lat1) * cosf(lon1),
				sinf(lat1),
				cosf(lat1) * sinf(lon1),
				1.0f
			};

			vertexDataSphere[start + 5].texcoord = {
				float(lonIndex + 1) / kSubdivision,
				1.0f - float(latIndex + 1) / kSubdivision
			};

			// 球では位置ベクトルを法線として使用できる
			for (int32_t i = 0; i < 6; ++i) {
				vertexDataSphere[start + i].normal = {
					vertexDataSphere[start + i].position.x,
					vertexDataSphere[start + i].position.y,
					vertexDataSphere[start + i].position.z
				};
			}
		}
	}

	//Viewportの設定
	D3D12_VIEWPORT viewport{};
	//クライアント領域のサイズに合わせて画面全体に表示
	viewport.Width = kClientWidth;
	viewport.Height = kClientHeight;
	viewport.TopLeftX = 0;
	viewport.TopLeftY = 0;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	//ScissorRectの設定
	D3D12_RECT scissorRect{};
	//基本的にビューポートと同じ矩形が構成されるようにする
	scissorRect.left = 0;
	scissorRect.right = kClientWidth;
	scissorRect.top = 0;
	scissorRect.bottom = kClientHeight;

	// ==============================
	// InfoQueue設定
	// ==============================

#ifdef _DEBUG

	Microsoft::WRL::ComPtr<ID3D12InfoQueue> infoQueue;

	if (SUCCEEDED(
		device->QueryInterface(
			IID_PPV_ARGS(&infoQueue)
		)
	)) {

		infoQueue->SetBreakOnSeverity(
			D3D12_MESSAGE_SEVERITY_CORRUPTION,
			TRUE
		);

		infoQueue->SetBreakOnSeverity(
			D3D12_MESSAGE_SEVERITY_ERROR,
			TRUE
		);

		infoQueue->SetBreakOnSeverity(
			D3D12_MESSAGE_SEVERITY_WARNING,
			TRUE
		);

		D3D12_MESSAGE_ID denyIds[] = {
			D3D12_MESSAGE_ID_RESOURCE_BARRIER_MISMATCHING_COMMAND_LIST_TYPE,
		};

		D3D12_MESSAGE_SEVERITY severities[] = {
			D3D12_MESSAGE_SEVERITY_INFO
		};

		D3D12_INFO_QUEUE_FILTER filter{};

		filter.DenyList.NumIDs = _countof(denyIds);
		filter.DenyList.pIDList = denyIds;

		filter.DenyList.NumSeverities = _countof(severities);
		filter.DenyList.pSeverityList = severities;

		infoQueue->PushStorageFilter(&filter);

		// ComPtrにより自動解放される
	}

#endif


	// ==============================
	// コマンドキュー生成
	// ==============================

	Microsoft::WRL::ComPtr<ID3D12CommandQueue> commandQueueOwner;
	ID3D12CommandQueue* commandQueue = nullptr; // 非所有参照。所有権はcommandQueueOwnerが管理

	D3D12_COMMAND_QUEUE_DESC queueDesc{};

	hr = device->CreateCommandQueue(
		&queueDesc,
		IID_PPV_ARGS(&commandQueueOwner)
	);

	assert(SUCCEEDED(hr));
	commandQueue = commandQueueOwner.Get();


	// ==============================
	// コマンドアロケータ生成
	// ==============================

	Microsoft::WRL::ComPtr<ID3D12CommandAllocator> commandAllocatorOwner;
	ID3D12CommandAllocator* commandAllocator = nullptr; // 非所有参照。所有権はcommandAllocatorOwnerが管理

	hr = device->CreateCommandAllocator(
		D3D12_COMMAND_LIST_TYPE_DIRECT,
		IID_PPV_ARGS(&commandAllocatorOwner)
	);

	assert(SUCCEEDED(hr));
	commandAllocator = commandAllocatorOwner.Get();


	// ==============================
	// コマンドリスト生成
	// ==============================

	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> commandListOwner;
	ID3D12GraphicsCommandList* commandList = nullptr; // 非所有参照。所有権はcommandListOwnerが管理

	hr = device->CreateCommandList(
		0,
		D3D12_COMMAND_LIST_TYPE_DIRECT,
		commandAllocator,
		nullptr,
		IID_PPV_ARGS(&commandListOwner)
	);

	assert(SUCCEEDED(hr));
	commandList = commandListOwner.Get();


	// ========================================
	// STEP 2-4-9 : フレーム用リソースをDirectXCommonへ移管
	// ========================================
	DirectXCommon dxCommon;
	const bool frameInitialized = dxCommon.InitializeFrameResources(
		factory.Get(), device.Get(), commandQueue, commandAllocator,
		commandList, hwnd, kClientWidth, kClientHeight, depthStencilResource.Get());
	assert(frameInitialized);
	if (!frameInitialized) return -1;

	// ImGuiとParticleとテクスチャで1つのSRVヒープを共有する。
	auto srvDescriptorheap = CreateDescriptorHeap(
		device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 128, true);
	// ImGuiのSRVは動的に確保する。Particle用の予約だけを維持する。
	constexpr uint32_t kParticleInstancingSrvIndex = 7;

	SrvManager srvManager;
	if (!srvManager.Initialize(device.Get(), srvDescriptorheap.Get()) ||
		!srvManager.Reserve(kParticleInstancingSrvIndex)) {
		Log(logStream, "[SrvManager] Initialization failed.\n");
		return -1;
	}

	TextureManager textureManager;
	if (!textureManager.Initialize(device.Get(), commandList, &srvManager)) {
		Log(logStream, "[TextureManager] Initialization failed.\n");
		return -1;
	}

	const auto loadTexture = [&](const std::string& path) {
		const TextureHandle texture = textureManager.Load(path);
		if (!IsValidTextureHandle(texture)) {
			Log(logStream, "[TextureManager] Failed to load: " + path + "\n");
		}
		return texture;
		};

	const TextureHandle checkerTexture = loadTexture("resources/uvChecker.png");
	const TextureHandle planeTexture = loadTexture(modelDataPlane.material.textureFilePath);
	const TextureHandle teapotTexture = loadTexture(modelDataTeapot.material.textureFilePath);
	const TextureHandle bunnyTexture = loadTexture(modelDataBunny.material.textureFilePath);
	const TextureHandle fenceTexture = loadTexture(modelDataFence.material.textureFilePath);
	const TextureHandle monsterBallTexture = loadTexture("resources/monsterBall.png");
	const TextureHandle blockTexture = loadTexture(modelDataBlock.material.textureFilePath);
	const TextureHandle rockTexture = loadTexture(
		"resources/Textures/Particles/RockBreak/rock_fragment_01.png");

	const TextureHandle requiredTextures[] = {
		checkerTexture, planeTexture, teapotTexture, bunnyTexture,
		fenceTexture, monsterBallTexture, blockTexture, rockTexture
	};
	if (!std::all_of(std::begin(requiredTextures), std::end(requiredTextures),
		IsValidTextureHandle)) {
		return -1;
	}

	// TextureManagerのハンドルをModelに保持する（画像の再読み込みはしない）。
	if (!modelPlane.SetDefaultTexture(planeTexture) ||
		!modelTeapot.SetDefaultTexture(teapotTexture) ||
		!modelBunny.SetDefaultTexture(bunnyTexture) ||
		!modelFence.SetDefaultTexture(fenceTexture) ||
		!modelBlock.SetDefaultTexture(blockTexture) ||
		!modelMultiMesh.SetDefaultTexture(checkerTexture)) {
		Log(logStream, "[Model] Texture binding failed.\n");
		return -1;
	}

	// MultiMeshは従来通り全MeshでuvCheckerを使用する。
	for (size_t i = 0; i < modelDataMultiMesh.materials.size(); ++i) {
		if (!modelMultiMesh.SetMaterialTexture(i, checkerTexture)) {
			return -1;
		}
	}

	// MultiMaterialの既存テクスチャ割り当てを維持する。
	for (size_t i = 0; i < modelDataMultiMaterial.materials.size(); ++i) {
		const auto& material = modelDataMultiMaterial.materials[i];
		const bool usesMonsterBall =
			material.textureFilePath.find("monsterBall.png") != std::string::npos;
		if (!modelMultiMaterial.SetMaterialTexture(i,
			usesMonsterBall ? monsterBallTexture : checkerTexture)) {
			return -1;
		}
	}

	hr = commandList->Close();
	if (FAILED(hr)) {
		Log(logStream, "[DirectX] Initial command list close failed.\n");
		return -1;
	}

	ID3D12CommandList* uploadLists[] = { commandList };
	commandQueue->ExecuteCommandLists(1, uploadLists);
	if (!dxCommon.SignalAndWait()) {
		Log(logStream, "[DirectX] Initial GPU upload failed.\n");
		return -1;
	}
	textureManager.ReleaseUploadResources();

	// STEP 3-9: 全OBJ描画をObject3dへ移行。ModelManagerのモデルを共有する。
	Object3d objectPlane;
	Object3d objectBlock;
	Object3d objectTeapot;
	Object3d objectBunny;
	Object3d objectFence;
	Object3d objectMultiMesh;
	Object3d objectMultiMaterial;
	Object3d objectSuzanne;

	// 従来の描画順を維持し、初期化・更新・描画を同じ一覧で管理する。
	struct ObjectEntry {
		Object3d* object;
		ModelHandle initialModel;
		const char* name;
	};
	const ObjectEntry objects[] = {
		{&objectPlane, modelHandlePlane, "Plane"},
		{&objectBlock, modelHandleBlock, "Block"},
		{&objectTeapot, modelHandleTeapot, "Object A"},
		{&objectBunny, modelHandleBunny, "Object B"},
		{&objectFence, modelHandleFence, "Fence"},
		{&objectMultiMesh, modelHandleMultiMesh, "MultiMesh"},
		{&objectMultiMaterial, modelHandleMultiMaterial, "MultiMaterial"},
		{&objectSuzanne, modelHandleSuzanne, "Suzanne"}
	};
	for (const auto& entry : objects) {
		if (!entry.object->Initialize(device.Get(), object3dCommon, modelManager,
			textureManager, entry.initialModel)) {
			Log(logStream, std::string("[Object3d] Initialization failed: ") + entry.name + "\n");
			return -1;
		}
	}

	// SphereとParticleは引き続き既存の描画方式を利用する。
	const auto textureSrvHandleGPU = textureManager.GetGPUHandle(checkerTexture);
	const auto textureSrvHandleGPU2 = textureManager.GetGPUHandle(planeTexture);
	const auto textureSrvHandleGPURock = textureManager.GetGPUHandle(rockTexture);

	// 3枚とも同じTextureHandleを使い、座標と切り取り範囲を個別に持つ。
	Sprite sprite;
	Sprite sprite2;
	Sprite sprite3;
	if (!sprite.Initialize(device.Get(), &spriteCommon, textureManager, checkerTexture) ||
		!sprite2.Initialize(device.Get(), &spriteCommon, textureManager, checkerTexture) ||
		!sprite3.Initialize(device.Get(), &spriteCommon, textureManager, checkerTexture)) {
		Log(logStream, "[Sprite] Initialization failed.\n");
		return -1;
	}

	sprite.SetPosition({ 0.0f, 0.0f });
	sprite.SetSize({ 640.0f, 360.0f });
	sprite.SetVisible(true);

	sprite2.SetPosition({ 680.0f, 240.0f });
	sprite2.SetSize({ 300.0f, 200.0f });
	sprite2.SetRotation(0.35f);
	sprite2.SetColor({ 0.4f, 0.7f, 1.0f, 1.0f });
	sprite2.SetAnchorPoint({ 0.5f, 0.5f });
	sprite2.SetVisible(true);

	sprite3.SetPosition({ 920.0f, 130.0f });
	sprite3.SetSize({ 280.0f, 280.0f });
	sprite3.SetColor({ 1.0f, 0.8f, 0.3f, 1.0f });
	sprite3.SetVisible(true);

	const Vector2 checkerSize = sprite3.GetTextureSize();
	const Vector2 initialCropOrigin = { 0.0f, 0.0f };
	const Vector2 initialCropSize = { checkerSize.x * 0.5f, checkerSize.y * 0.5f };
	sprite3.SetTextureRect(initialCropOrigin, initialCropSize);

	// ==========================================
	// ParticleManager初期化
	// ==========================================

	ParticleManager particleManager;
	ParticleEditor particleEditor;

	ParticleManager::InitializeInfo particleInfo{};

	// DirectX12
	particleInfo.device = device.Get();

	particleInfo.srvHeap = srvDescriptorheap.Get();
	particleInfo.srvDescriptorSize = srvManager.GetDescriptorSize();
	particleInfo.instancingSrvIndex = kParticleInstancingSrvIndex;

	particleInfo.maxInstanceCount = 1000;

	// DXC
	particleInfo.dxcUtils = dxcUtils;
	particleInfo.dxcCompiler = dxcCompiler;
	particleInfo.includeHandler = dxcIncludeHandler.Get();

	// ==========================================
	// Shaderの読み込みパス
	// ==========================================

	particleInfo.vertexShaderPath =
		L"Shaders/Particle/Particle.VS.hlsl";

	particleInfo.pixelShaderPath =
		L"Shaders/Particle/Particle.PS.hlsl";

	// ==========================================
	// ParticleManagerの初期化
	// ==========================================

	bool particleInitialized =
		particleManager.Initialize(particleInfo);

	// 初期化結果を確認
	assert(particleInitialized);

	// ==========================================
	// ParticleEditorの初期化
	// ==========================================

	if (particleInitialized) {
		particleEditor.Initialize(&particleManager);
	}

	// ==========================================
	// Particle生成テスト
	// ==========================================

	// Emitterモードに切り替え
	particleManager.SetParticleMode(
		ParticleManager::ParticleMode::kEmitter
	);

	// Billboardを有効化
	particleManager.SetBillboardType(
		ParticleManager::BillboardType::kSpherical
	);

	// ParticleはSPACEキーで破壊したときに生成する。



	// ==========================================
	// ImGuiManager初期化（共有SRVヒープを借用）
	// ==========================================
	ImGuiManager imguiManager;
	ImGuiManager::InitializeInfo imguiInfo{};
	imguiInfo.hwnd = hwnd;
	imguiInfo.device = device.Get();
	imguiInfo.commandQueue = commandQueue;
	imguiInfo.srvManager = &srvManager;
	imguiInfo.numFramesInFlight = dxCommon.GetBackBufferCount();
	imguiInfo.rtvFormat = dxCommon.GetRTVFormat();
	imguiInfo.dsvFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;

	// 非Debug構成では初期化は空処理となり、trueが返る。
	if (!imguiManager.Initialize(imguiInfo)) {
		Log(logStream, "[ImGuiManager] Initialization failed.\n");
		return -1;
	}

	// 初期化成功後だけWinAppに非所有参照を登録する。
	winApp.SetImGuiManager(&imguiManager);

#ifdef USE_IMGUI
	// 個別のテクスチャ確認UIはEditor側で管理する。
	TextureInspector textureInspector;
#endif

	// ==========================================
	// XAudio2の初期化
	// ==========================================

	Microsoft::WRL::ComPtr<IXAudio2> xAudio2;
	IXAudio2MasteringVoice* masterVoice;

	// XAudio2エンジンのインスタンスを生成
	hr = XAudio2Create(
		&xAudio2,
		0,
		XAUDIO2_DEFAULT_PROCESSOR
	);

	// マスターボイス生成
	hr = xAudio2->CreateMasteringVoice(&masterVoice);



	// 各OBJのTransformはObject3d内部に保持する。初期値は従来と同じ。
	objectPlane.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {0.0f, std::numbers::pi_v<float>, 0.0f}, {0.0f, 0.0f, 0.0f}
		});
	objectTeapot.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {}, {0.0f, 0.0f, 0.0f}
		});
	objectBlock.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {}, {0.0f, 0.0f, 0.0f}
		});
	bool isBlockIntact = true;
	objectBunny.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {}, {0.0f, 1.0f, 0.0f}
		});
	objectFence.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {}, {0.0f, 0.0f, 0.0f}
		});
	objectMultiMesh.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {}, {-3.0f, 1.5f, 0.0f}
		});
	objectMultiMaterial.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {}, {2.0f, 1.5f, 0.0f}
		});
	objectSuzanne.SetTransform(Transform{
		{1.0f, 1.0f, 1.0f}, {}, {3.0f, 1.5f, -1.0f}
		});

	// 手続き生成のSphereは既存のTransformを維持する。
	Transform transformSphere{
		{1.0f, 1.0f, 1.0f},
		{0.0f, 0.0f, 0.0f},
		{-3.0f, 0.0f, 0.0f}
	};
	Transform cameraTransform{
		// Scale
		{1.0f, 1.0f, 1.0f},

		// Rotate：X軸を45度下向きに回転
		{0.785398f, 0.0f, 0.0f},

		// Translate：岩の斜め上・手前に配置
		{0.0f, 7.0f, -7.0f}
	};

	bool useModelTexture = false;

	// ==============================
	// Lighting方式
	// ==============================
	int32_t lightingType =
		static_cast<int32_t>(LightingType::kNone);

	const char* lightingTypeNames[] = {
		"None",
		"Lambert",
		"Half Lambert"
	};

	// ==============================
	// 描画ON・OFF
	// ==============================
	bool isDrawPlane = false;
	bool isDrawSphere = false;
	bool isDrawTeapot = false;
	bool isDrawBunny = false;
	bool isDrawMultiMesh = false;
	bool isDrawMultiMaterial = false;
	bool isDrawSuzanne = false;
	bool isDrawFence = false;

	// 課題確認用。既存の描画設定や岩の破壊状態は保持したまま、2体だけ描画する。
	bool isolateModelDemo = false;

	// ==========================================
	// Billboard設定
	// ==========================================

	// Billboardの種類
	// 0: None / 1: Spherical / 2: Cylindrical
	int billboardType = 1;

	// ==========================================
	// Particle更新時間
	// ==========================================
	FrameRateController frameRateController;
	const float deltaTime = frameRateController.GetFixedDeltaTime();

	//音声読み込み
	SoundData soundData1 = SoundLoadWave("resources/Alarm01.wav");

	DebugCamera debugCamera;
	debugCamera.Initialize();

	// WindowProcから触れるようにする
	gDebugCamera = &debugCamera;

	// false：通常カメラ
	// true ：デバッグカメラ
	bool isDebugCamera = false;

	// ==============================
	// メインループ
	// ==============================

	while (winApp.ProcessMessage()) {

		// ==============================
		// Windowsメッセージ処理
		// ==============================

		// Windowsメッセージを処理した場合は
		// 今回のゲーム更新・描画をスキップする
		if (winApp.HasProcessedMessage()) {
			continue;
		}

		// フレーム時間の計測開始
		frameRateController.BeginFrame();


		// ==========================================
		// キーボード情報の取得
		// ==========================================

		input->Update();

		//使い方サンプル
		//数字の0キーが押されていたら
		// 押している間
		if (input->PushKey(DIK_0)) {
			OutputDebugStringA("Hit 0\n");	//出力ウィンドウに「Hit 0」と表示
		}

		// 押した瞬間
		if (input->TriggerKey(DIK_1)) {
			//音声再生
			SoundPlayWave(xAudio2.Get(), soundData1);
		}

		// 離した瞬間
		if (input->ReleaseKey(DIK_2)) {
			OutputDebugStringA("Hit 2\n");
		}

		// 岩の破壊と復元：押した瞬間だけ反応する
		if (input->TriggerKey(DIK_SPACE) && isBlockIntact) {
			isBlockIntact = false;
			particleManager.Emit(objectBlock.GetTransform().translate, 24);
		}
		if (input->TriggerKey(DIK_R)) {
			isBlockIntact = true;
			particleManager.ClearParticles();
		}

		// ==============================
		// マウスホイール入力
		// ==============================

		// WinAppからホイール移動量を取得
		const float wheelDelta = winApp.GetWheelDelta();

		// DebugCameraへホイール入力を渡す
		if (wheelDelta != 0.0f) {
			debugCamera.AddWheelDelta(wheelDelta);
		}

		// 次の入力に備えてリセット
		winApp.ResetWheelDelta();


		// F1：通常カメラとデバッグカメラを切り替え
		if (input->TriggerKey(DIK_F1)) {
			isDebugCamera = !isDebugCamera;
		}

		// F2：デバッグカメラのモード切り替え
		if (
			isDebugCamera &&
			input->TriggerKey(DIK_F2)
			) {
			debugCamera.ToggleMode();
		}

		// デバッグカメラ中だけ更新
		if (isDebugCamera) {
			debugCamera.Update();
		}

		// 描画前処理はDirectXCommonへ集約
		if (!dxCommon.PreDraw()) {
			assert(false && "DirectXCommon::PreDraw failed");
			break;
		}

		srvManager.PreDraw(commandList);

		// ==========================================
		// ImGui開始（PreDrawで前フレームのGPU完了を待機済み）
		// ==========================================
		imguiManager.BeginFrame();

#ifdef USE_IMGUI


		// ========================================
		// Particle Editor
		// ========================================
		particleEditor.Draw();

		// 読み込み済み画像を同じSRVでImGuiへ表示する。
		textureInspector.Draw(textureManager, srvManager, requiredTextures,
			imguiManager, kParticleInstancingSrvIndex);

		// ========================================
		// 操作説明ウィンドウ
		// ========================================

		// ウィンドウの表示位置（左下）
		ImGui::SetNextWindowPos(
			ImVec2(20.0f, static_cast<float>(kClientHeight) - 100.0f),
			ImGuiCond_Always
		);

		// ウィンドウの背景を少し透明にする
		ImGui::SetNextWindowBgAlpha(0.75f);

		// ウィンドウの設定
		ImGuiWindowFlags windowFlags =
			ImGuiWindowFlags_NoTitleBar |
			ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_AlwaysAutoResize |
			ImGuiWindowFlags_NoMove |
			ImGuiWindowFlags_NoSavedSettings |
			ImGuiWindowFlags_NoFocusOnAppearing;

		// 操作説明の表示
		ImGui::Begin("Control Guide", nullptr, windowFlags);

		ImGui::TextUnformatted("CONTROLS");
		ImGui::Separator();

		ImGui::Text("SPACE : Play / Break");
		ImGui::Text("R     : Reset");

		ImGui::End();


		// STEP 3-10: モデル共有・切り替え・個別Transformの確認を1つのUIに集約。
		ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(390.0f, 560.0f), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Model Inspector")) {
			ImGui::Text("Cached models: %zu", modelManager.GetModelCount());
			ImGui::Text("Teapot cache: %s", modelCachePassed ? "PASSED" : "FAILED");
			ImGui::Text("New model loading: %s", modelManager.IsLoadingEnabled() ? "ENABLED" : "LOCKED");
			static const char* lastSwitchStatus = "Not tested";

			if (ImGui::Button("Show shared Teapots")) {
				if (objectTeapot.SetModel(modelHandleTeapot) &&
					objectBunny.SetModel(modelHandleTeapot)) {
					isDrawTeapot = true;
					isDrawBunny = true;
					isolateModelDemo = true;
					// デモ開始時だけTransformを初期化する。
					objectTeapot.SetTransform(Transform{ {1.0f, 1.0f, 1.0f}, {}, {-1.8f, 0.0f, 0.0f} });
					objectBunny.SetTransform(Transform{ {1.0f, 1.0f, 1.0f}, {}, {1.8f, 0.0f, 0.0f} });
					isDebugCamera = false;
					lastSwitchStatus = "Not tested (demo reset)";
				}
				else {
					lastSwitchStatus = "FAILED (demo reset)";
					Log(logStream, "[Object3d] Demo reset failed.\n");
				}
			}
			ImGui::Checkbox("Isolate model demo", &isolateModelDemo);
			ImGui::Checkbox("Draw Object A", &isDrawTeapot);
			ImGui::SameLine();
			ImGui::Checkbox("Draw Object B", &isDrawBunny);

			// Loadは呼ばず、登録済みのハンドルだけを交換する。
			const ModelHandle switchHandles[] = { modelHandleTeapot, modelHandleBunny };
			const char* switchNames[] = { "Teapot", "Bunny" };
			const auto sameVector = [](const Vector3& a, const Vector3& b) {
				return a.x == b.x && a.y == b.y && a.z == b.z;
				};
			const auto drawModelCombo = [&](const char* label, Object3d& object) {
				int selected = object.GetModelHandle() == modelHandleTeapot ? 0 :
					(object.GetModelHandle() == modelHandleBunny ? 1 : -1);
				if (ImGui::Combo(label, &selected, switchNames, 2) &&
					selected >= 0 && selected < 2) {
					const Transform before = object.GetTransform();
					const size_t countBefore = modelManager.GetModelCount();
					const bool switched = object.SetModel(switchHandles[selected]);
					const Transform& after = object.GetTransform();
					const bool preserved = sameVector(before.translate, after.translate) &&
						sameVector(before.rotate, after.rotate) && sameVector(before.scale, after.scale);
					const bool countUnchanged = modelManager.GetModelCount() == countBefore;
					const bool passed = switched && preserved && countUnchanged;
					lastSwitchStatus = passed ? "PASSED" : "FAILED";
					if (!passed) {
						Log(logStream, "[Object3d] Model switch verification failed.\n");
					}
				}
				};
			drawModelCombo("Object A model", objectTeapot);
			drawModelCombo("Object B model", objectBunny);
			ImGui::Text("Switch check: %s", lastSwitchStatus);
			ImGui::TextUnformatted("Checks Transform and cached count during SetModel.");

			const auto drawTransform = [](const char* label, Object3d& object, float maxScale) {
				if (ImGui::CollapsingHeader(label)) {
					ImGui::PushID(label);
					Transform& transform = object.GetTransform();
					ImGui::DragFloat3("Translate", &transform.translate.x, 0.01f);
					ImGui::DragFloat3("Scale", &transform.scale.x, 0.01f, 0.001f, maxScale);
					ImGui::SliderAngle("Rotate X", &transform.rotate.x);
					ImGui::SliderAngle("Rotate Y", &transform.rotate.y);
					ImGui::SliderAngle("Rotate Z", &transform.rotate.z);
					ImGui::PopID();
				}
				};
			drawTransform("Object A Transform", objectTeapot, 10.0f);
			drawTransform("Object B Transform", objectBunny, 100.0f);
		}
		ImGui::End();

		ImGui::Begin("Material");
		ImGui::TextUnformatted("Model switching and A/B transforms: Model Inspector");

		// ==============================
		// 描画設定
		// ==============================
		ImGui::SeparatorText("Draw Settings");

		ImGui::Checkbox("Draw Plane", &isDrawPlane);
		ImGui::Checkbox("Draw Fence", &isDrawFence);
		ImGui::Checkbox("Draw Object A (Teapot slot)", &isDrawTeapot);
		ImGui::Checkbox("Draw Object B (Bunny slot)", &isDrawBunny);
		ImGui::Checkbox("Draw MultiMesh", &isDrawMultiMesh);
		ImGui::Checkbox("Draw MultiMaterial", &isDrawMultiMaterial);
		ImGui::Checkbox("Draw Suzanne", &isDrawSuzanne);
		ImGui::Checkbox("Draw Sphere", &isDrawSphere);
		// ========================================
		// Spriteの表示・非表示
		// ========================================
		bool spriteVisible = sprite.IsVisible();

		if (ImGui::Checkbox("Draw Sprite", &spriteVisible)) {
			sprite.SetVisible(spriteVisible);
		}

		// ==============================
		// MultiMesh操作
		// ==============================
		if (ImGui::CollapsingHeader(
			"MultiMesh Transform",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {
			ImGui::Text(
				"Mesh Count : %d",
				static_cast<int>(
					modelDataMultiMesh.meshes.size()
					)
			);

			for (
				const MeshData& mesh :
				modelDataMultiMesh.meshes
				) {
				ImGui::BulletText(
					"%s : %d vertices",
					mesh.name.c_str(),
					static_cast<int>(
						mesh.vertices.size()
						)
				);
			}

			ImGui::DragFloat3(
				"MultiMesh Translate",
				&objectMultiMesh.GetTransform().translate.x,
				0.01f
			);

			ImGui::DragFloat3(
				"MultiMesh Scale",
				&objectMultiMesh.GetTransform().scale.x,
				0.01f,
				0.01f,
				10.0f
			);

			ImGui::SliderAngle(
				"MultiMesh Rotate X",
				&objectMultiMesh.GetTransform().rotate.x
			);

			ImGui::SliderAngle(
				"MultiMesh Rotate Y",
				&objectMultiMesh.GetTransform().rotate.y
			);

			ImGui::SliderAngle(
				"MultiMesh Rotate Z",
				&objectMultiMesh.GetTransform().rotate.z
			);
		}

		// ==============================
		// MultiMaterial操作
		// ==============================
		if (ImGui::CollapsingHeader(
			"MultiMaterial Transform",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {
			ImGui::Text(
				"Mesh Count : %d",
				static_cast<int>(
					modelDataMultiMaterial.meshes.size()
					)
			);

			for (
				const MeshData& mesh :
				modelDataMultiMaterial.meshes
				) {
				const MaterialData& material =
					modelDataMultiMaterial.materials[
						mesh.materialIndex
					];

				ImGui::BulletText(
					"%s / %s / %s",
					mesh.name.c_str(),
					material.name.c_str(),
					material.textureFilePath.c_str()
				);
			}

			ImGui::DragFloat3(
				"MultiMaterial Translate",
				&objectMultiMaterial.GetTransform().translate.x,
				0.01f
			);

			ImGui::DragFloat3(
				"MultiMaterial Scale",
				&objectMultiMaterial.GetTransform().scale.x,
				0.01f,
				0.01f,
				10.0f
			);

			ImGui::SliderAngle(
				"MultiMaterial Rotate X",
				&objectMultiMaterial.GetTransform().rotate.x
			);

			ImGui::SliderAngle(
				"MultiMaterial Rotate Y",
				&objectMultiMaterial.GetTransform().rotate.y
			);

			ImGui::SliderAngle(
				"MultiMaterial Rotate Z",
				&objectMultiMaterial.GetTransform().rotate.z
			);
		}

		ImGui::ColorEdit4("Color", &materialColor.x);
		ImGui::Checkbox(
			"Use Model Texture (Sphere)",
			&useModelTexture
		);

		// ==============================
		// OBJモデル操作
		// ==============================
		if (ImGui::CollapsingHeader(
			"Plane Transform",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {

			ImGui::DragFloat3(
				"Plane Translate",
				&objectPlane.GetTransform().translate.x,
				0.01f
			);

			ImGui::DragFloat3(
				"Plane Scale",
				&objectPlane.GetTransform().scale.x,
				0.01f,
				0.01f,
				10.0f
			);

			ImGui::SliderAngle(
				"Plane Rotate X",
				&objectPlane.GetTransform().rotate.x
			);

			ImGui::SliderAngle(
				"Plane Rotate Y",
				&objectPlane.GetTransform().rotate.y
			);

			ImGui::SliderAngle(
				"Plane Rotate Z",
				&objectPlane.GetTransform().rotate.z
			);
		}

		// ==============================
		// Sphere操作
		// ==============================
		if (ImGui::CollapsingHeader(
			"Sphere Transform",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {

			ImGui::DragFloat3(
				"Sphere Translate",
				&transformSphere.translate.x,
				0.01f
			);

			ImGui::DragFloat3(
				"Sphere Scale",
				&transformSphere.scale.x,
				0.01f,
				0.01f,
				10.0f
			);

			ImGui::SliderAngle(
				"Sphere Rotate X",
				&transformSphere.rotate.x
			);

			ImGui::SliderAngle(
				"Sphere Rotate Y",
				&transformSphere.rotate.y
			);

			ImGui::SliderAngle(
				"Sphere Rotate Z",
				&transformSphere.rotate.z
			);
		}

		// ==============================
		// Suzanne操作
		// ==============================
		if (ImGui::CollapsingHeader(
			"Suzanne Transform",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {
			ImGui::ColorEdit4(
				"Suzanne Color",
				&suzanneColor.x
			);

			ImGui::DragFloat3(
				"Suzanne Translate",
				&objectSuzanne.GetTransform().translate.x,
				0.01f
			);

			ImGui::DragFloat3(
				"Suzanne Scale",
				&objectSuzanne.GetTransform().scale.x,
				0.01f,
				0.01f,
				10.0f
			);

			ImGui::SliderAngle(
				"Suzanne Rotate X",
				&objectSuzanne.GetTransform().rotate.x
			);

			ImGui::SliderAngle(
				"Suzanne Rotate Y",
				&objectSuzanne.GetTransform().rotate.y
			);

			ImGui::SliderAngle(
				"Suzanne Rotate Z",
				&objectSuzanne.GetTransform().rotate.z
			);
		}


		// ==============================
		// Fence操作
		// ==============================
		if (ImGui::CollapsingHeader(
			"Fence Transform",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {
			ImGui::DragFloat3(
				"Fence Translate",
				&objectFence.GetTransform().translate.x,
				0.01f
			);

			ImGui::DragFloat3(
				"Fence Scale",
				&objectFence.GetTransform().scale.x,
				0.01f,
				0.01f,
				10.0f
			);

			ImGui::SliderAngle(
				"Fence Rotate Y",
				&objectFence.GetTransform().rotate.y
			);
		}

		// ===== ライト操作 =====
		ImGui::Separator();
		ImGui::SeparatorText("Lighting");

		ImGui::Combo(
			"Lighting Type",
			&lightingType,
			lightingTypeNames,
			IM_ARRAYSIZE(lightingTypeNames)
		);

		// 色
		ImGui::ColorEdit4("Light Color", &directionalLightData->color.x);

		// 向き（重要）
		ImGui::DragFloat3("Light Direction", &directionalLightData->direction.x, 0.01f);

		// 強さ
		ImGui::DragFloat("Intensity", &directionalLightData->intensity, 0.01f, 0.0f, 10.0f);


		// ===== uvTransform操作 =====


		// ========================================
		// Sprite Settings
		// ========================================
		if (ImGui::CollapsingHeader(
			"Sprite Settings",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {

			// ========================================
			// 操作対象の選択
			// ========================================
			static int selectedSpriteIndex = 2;
			ImGui::Text("Cached textures: %zu", textureManager.GetTextureCount());

			const char* spriteNames[] = {
				"Sprite 1",
				"Sprite 2",
				"Sprite 3"
			};

			Sprite* sprites[] = {
				&sprite,
				&sprite2,
				&sprite3
			};

			ImGui::Combo(
				"Target Sprite",
				&selectedSpriteIndex,
				spriteNames,
				IM_ARRAYSIZE(spriteNames)
			);

			// 選択中のSprite
			Sprite* targetSprite = sprites[selectedSpriteIndex];

			ImGui::Separator();

			// ========================================
			// 表示・非表示
			// ========================================
			bool visible = targetSprite->IsVisible();

			if (ImGui::Checkbox("Draw Sprite", &visible)) {
				targetSprite->SetVisible(visible);
			}

			// ========================================
			// 座標
			// ========================================
			Vector2 position = targetSprite->GetPosition();

			if (ImGui::DragFloat2(
				"Position",
				&position.x,
				1.0f
			)) {
				targetSprite->SetPosition(position);
			}

			// ========================================
			// サイズ
			// ========================================
			Vector2 size = targetSprite->GetSize();

			if (ImGui::DragFloat2(
				"Size",
				&size.x,
				1.0f,
				1.0f,
				2000.0f
			)) {
				targetSprite->SetSize(size);
			}

			// ========================================
			// 回転
			// ========================================
			float rotation = targetSprite->GetRotation();

			if (ImGui::SliderAngle(
				"Rotation",
				&rotation
			)) {
				targetSprite->SetRotation(rotation);
			}

			// ========================================
			// アンカーポイント
			// ========================================
			Vector2 anchorPoint = targetSprite->GetAnchorPoint();

			if (ImGui::DragFloat2(
				"Anchor Point",
				&anchorPoint.x,
				0.01f,
				0.0f,
				1.0f
			)) {
				targetSprite->SetAnchorPoint(anchorPoint);
			}

			// ========================================
			// 色
			// ========================================
			Vector4 color = targetSprite->GetColor();

			if (ImGui::ColorEdit4(
				"Color",
				&color.x
			)) {
				targetSprite->SetColor(color);
			}

			ImGui::Separator();

			// ========================================
			// UV Translate
			// ========================================
			Vector2 uvTranslate = targetSprite->GetUVTranslate();

			if (ImGui::DragFloat2(
				"UV Translate",
				&uvTranslate.x,
				0.01f,
				-10.0f,
				10.0f
			)) {
				targetSprite->SetUVTranslate(uvTranslate);
			}

			// ========================================
			// UV Scale
			// ========================================
			Vector2 uvScale = targetSprite->GetUVScale();

			if (ImGui::DragFloat2(
				"UV Scale",
				&uvScale.x,
				0.01f,
				0.0f,
				10.0f
			)) {
				targetSprite->SetUVScale(uvScale);
			}

			// ========================================
			// UV Rotation
			// ========================================
			float uvRotation = targetSprite->GetUVRotation();

			if (ImGui::SliderAngle(
				"UV Rotation",
				&uvRotation
			)) {
				targetSprite->SetUVRotation(uvRotation);
			}

			ImGui::Separator();


			// ========================================
			// Texture Rect Settings
			// ========================================
			ImGui::Separator();

			if (ImGui::TreeNode("Texture Rect Settings")) {

				// 元のテクスチャサイズを取得
				const Vector2 textureSize =
					targetSprite->GetTextureSize();

				ImGui::Text(
					"Texture Size: %.0f x %.0f",
					textureSize.x,
					textureSize.y
				);

				// テクスチャサイズが有効な場合
				if (textureSize.x >= 1.0f &&
					textureSize.y >= 1.0f) {

					// 切り抜きの有効・無効
					bool useTextureRect =
						targetSprite->IsTextureRectEnabled();

					if (ImGui::Checkbox(
						"Use Texture Rect",
						&useTextureRect
					)) {

						if (useTextureRect) {

							// 初期状態では画像全体を指定
							targetSprite->SetTextureRect(
								{ 0.0f, 0.0f },
								textureSize
							);

						}
						else {

							targetSprite->ResetTextureRect();
						}
					}

					// 切り抜きが有効な場合
					if (useTextureRect) {

						Vector2 leftTop =
							targetSprite->GetTextureLeftTop();

						Vector2 rectSize =
							targetSprite->GetTextureRectSize();

						bool changed = false;

						// ========================================
						// 切り抜き開始座標
						// ========================================
						if (ImGui::DragFloat2(
							"Rect Left Top",
							&leftTop.x,
							1.0f
						)) {
							changed = true;
						}

						// ========================================
						// 切り抜きサイズ
						// ========================================
						if (ImGui::DragFloat2(
							"Rect Size",
							&rectSize.x,
							1.0f
						)) {
							changed = true;
						}

						// ========================================
						// 切り抜き範囲の制限
						// ========================================
						leftTop.x = std::clamp(
							leftTop.x,
							0.0f,
							textureSize.x - 1.0f
						);

						leftTop.y = std::clamp(
							leftTop.y,
							0.0f,
							textureSize.y - 1.0f
						);

						rectSize.x = std::clamp(
							rectSize.x,
							1.0f,
							textureSize.x - leftTop.x
						);

						rectSize.y = std::clamp(
							rectSize.y,
							1.0f,
							textureSize.y - leftTop.y
						);

						// 設定の反映
						if (changed) {

							targetSprite->SetTextureRect(
								leftTop,
								rectSize
							);
						}

						// ========================================
						// UV座標の確認
						// ========================================
						ImGui::Text(
							"UV Left Top: %.3f, %.3f",
							leftTop.x / textureSize.x,
							leftTop.y / textureSize.y
						);

						ImGui::Text(
							"UV Right Bottom: %.3f, %.3f",
							(leftTop.x + rectSize.x) / textureSize.x,
							(leftTop.y + rectSize.y) / textureSize.y
						);
					}

					// ========================================
					// 切り抜き設定のリセット
					// ========================================
					if (ImGui::Button("Reset Texture Rect")) {
						targetSprite->ResetTextureRect();
					}

				}
				else {

					ImGui::Text("Invalid Texture Size");
				}

				ImGui::TreePop();
			}


			// ========================================
			// 選択中のSpriteの設定をリセット
			// ========================================
			if (ImGui::Button("Reset Selected Sprite")) {

				targetSprite->SetVisible(true);

				switch (selectedSpriteIndex) {

				case 0:
					targetSprite->SetPosition({ 0.0f, 0.0f });
					targetSprite->SetSize({ 640.0f, 360.0f });
					targetSprite->SetRotation(0.0f);
					targetSprite->SetAnchorPoint({ 0.0f, 0.0f });
					targetSprite->SetColor({
						1.0f, 1.0f, 1.0f, 1.0f
						});
					break;

				case 1:
					targetSprite->SetPosition({ 680.0f, 240.0f });
					targetSprite->SetSize({ 300.0f, 200.0f });
					targetSprite->SetRotation(0.35f);
					targetSprite->SetAnchorPoint({ 0.5f, 0.5f });
					targetSprite->SetColor({
						0.4f, 0.7f, 1.0f, 1.0f
						});
					break;

				case 2:
					targetSprite->SetPosition({ 920.0f, 130.0f });
					targetSprite->SetSize({ 280.0f, 280.0f });
					targetSprite->SetRotation(0.0f);
					targetSprite->SetAnchorPoint({ 0.0f, 0.0f });
					targetSprite->SetColor({
						1.0f, 0.8f, 0.3f, 1.0f
						});
					break;
				}

				// 共通のUV初期設定
				targetSprite->SetUVTranslate({ 0.0f, 0.0f });
				targetSprite->SetUVScale({ 1.0f, 1.0f });
				targetSprite->SetUVRotation(0.0f);
				if (targetSprite == &sprite3) {
					targetSprite->SetTextureRect(initialCropOrigin, initialCropSize);
				}
				else {
					targetSprite->ResetTextureRect();
				}
			}
		}

		// ===== デバッグカメラ操作 =====
		ImGui::Separator();
		ImGui::Text("Debug Camera");

		// 通常カメラとデバッグカメラ切り替え
		ImGui::Checkbox("Use Debug Camera", &isDebugCamera);

		if (isDebugCamera) {

			int cameraMode =
				static_cast<int>(
					debugCamera.GetMode()
					);

			const char* modeNames[] = {
				"Orbit",
				"Free"
			};

			if (ImGui::Combo(
				"Camera Mode",
				&cameraMode,
				modeNames,
				IM_ARRAYSIZE(modeNames)
			)) {
				debugCamera.SetMode(
					static_cast<DebugCamera::Mode>(
						cameraMode
						)
				);
			}

			if (
				debugCamera.GetMode() ==
				DebugCamera::Mode::kOrbit
				) {

				ImGui::Text("Orbit Camera");

				// 注目点
				ImGui::DragFloat3(
					"Camera Target",
					&debugCamera.GetTarget().x,
					0.01f
				);

				// 回転
				ImGui::SliderAngle(
					"Camera Rotate X",
					&debugCamera.GetRotation().x,
					-89.0f,
					89.0f
				);

				ImGui::SliderAngle(
					"Camera Rotate Y",
					&debugCamera.GetRotation().y,
					-180.0f,
					180.0f
				);

				// 距離
				ImGui::DragFloat(
					"Camera Distance",
					&debugCamera.GetDistance(),
					0.1f,
					0.5f,
					500.0f
				);

				// 操作速度
				ImGui::DragFloat(
					"Camera Rotate Speed",
					&debugCamera.GetRotateSpeed(),
					0.0001f,
					0.0001f,
					0.1f,
					"%.4f"
				);

				ImGui::DragFloat(
					"Camera Pan Speed",
					&debugCamera.GetPanSpeed(),
					0.001f,
					0.001f,
					1.0f,
					"%.3f"
				);

				ImGui::DragFloat(
					"Camera Zoom Speed",
					&debugCamera.GetZoomSpeed(),
					0.01f,
					0.01f,
					10.0f
				);

				ImGui::Text(
					"Middle Drag : Orbit"
				);

				ImGui::Text(
					"Shift + Middle Drag : Pan"
				);

				ImGui::Text(
					"Mouse Wheel : Zoom"
				);

			}
			else {

				ImGui::Text("Free Camera");

				ImGui::DragFloat3(
					"Camera Position",
					&debugCamera.GetTranslation().x,
					0.01f
				);

				ImGui::DragFloat(
					"Move Speed",
					&debugCamera.GetMoveSpeed(),
					0.01f,
					0.01f,
					10.0f
				);

				ImGui::Text(
					"Right Drag : Rotate"
				);

				ImGui::Text(
					"WASD : Move"
				);

				ImGui::Text(
					"Space / Shift : Up Down"
				);
			}

			ImGui::SliderAngle(
				"Camera Rotate X",
				&debugCamera.GetRotation().x,
				-89.0f,
				89.0f
			);

			ImGui::SliderAngle(
				"Camera Rotate Y",
				&debugCamera.GetRotation().y,
				-180.0f,
				180.0f
			);

			ImGui::DragFloat(
				"Rotate Speed",
				&debugCamera.GetRotateSpeed(),
				0.0001f,
				0.0001f,
				0.1f,
				"%.4f"
			);

			if (ImGui::Button(
				"Reset Debug Camera"
			)) {
				debugCamera.Reset();
			}
		}

		// ==============================
		// GamePad情報
		// ==============================
		if (ImGui::CollapsingHeader(
			"GamePad",
			ImGuiTreeNodeFlags_DefaultOpen
		)) {
			const bool isConnected =
				input->IsGamePadConnected();

			if (isConnected) {
				ImGui::Text("Connected : Yes");

				const GamePadStick leftStick =
					input->GetLeftStick();

				const GamePadStick rightStick =
					input->GetRightStick();

				const float leftTrigger =
					input->GetLeftTrigger();

				const float rightTrigger =
					input->GetRightTrigger();

				ImGui::Text(
					"Left Stick  : %.2f, %.2f",
					leftStick.x,
					leftStick.y
				);

				ImGui::Text(
					"Right Stick : %.2f, %.2f",
					rightStick.x,
					rightStick.y
				);

				ImGui::Text(
					"Left Trigger  : %.2f",
					leftTrigger
				);

				ImGui::Text(
					"Right Trigger : %.2f",
					rightTrigger
				);

				ImGui::Separator();

				ImGui::Text(
					"A : %s",
					input->PushButton(
						XINPUT_GAMEPAD_A
					)
					? "ON"
					: "OFF"
				);

				ImGui::Text(
					"B : %s",
					input->PushButton(
						XINPUT_GAMEPAD_B
					)
					? "ON"
					: "OFF"
				);

				ImGui::Text(
					"X : %s",
					input->PushButton(
						XINPUT_GAMEPAD_X
					)
					? "ON"
					: "OFF"
				);

				ImGui::Text(
					"Y : %s",
					input->PushButton(
						XINPUT_GAMEPAD_Y
					)
					? "ON"
					: "OFF"
				);
			}
			else {
				ImGui::Text("Connected : No");
			}
		}

		ImGui::End();



		// Model Inspectorの行列表示はObject3dの更新後に追加する。
#endif
		// ========================================
		// Spriteの更新処理
		// ========================================

		// 画面サイズ
		const float spriteScreenWidth =
			static_cast<float>(kClientWidth);

		const float spriteScreenHeight =
			static_cast<float>(kClientHeight);

		// Sprite1の更新
		sprite.Update(
			spriteScreenWidth,
			spriteScreenHeight
		);

		// Sprite2の更新
		sprite2.Update(
			spriteScreenWidth,
			spriteScreenHeight
		);

		// Sprite3の更新
		sprite3.Update(
			spriteScreenWidth,
			spriteScreenHeight
		);

		// 既存のImGui色・ライティング設定を各Object3dへ反映する。
		Material objectMaterial{};
		objectMaterial.color = materialColor;
		objectMaterial.lightingType = lightingType;
		objectMaterial.uvTransform = Matrix::MakeIdentity4x4();
		Material suzanneMaterial = objectMaterial;
		suzanneMaterial.color = suzanneColor;

		// Sphereは従来の専用CBVを使用する。
		*materialData = objectMaterial;
		const Matrix4x4 worldMatrixSphere = Matrix::MakeAffineMatrix(
			transformSphere.scale, transformSphere.rotate, transformSphere.translate);
		// ==============================
		// カメラ切り替え
		// ==============================
		Matrix4x4 viewMatrix{};

		if (isDebugCamera) {

			viewMatrix =
				debugCamera.GetViewMatrix();

		}
		else {

			Matrix4x4 cameraMatrix =
				Matrix::MakeAffineMatrix(
					cameraTransform.scale,
					cameraTransform.rotate,
					cameraTransform.translate
				);

			viewMatrix =
				Matrix::Inverse(cameraMatrix);
		}

		// ==============================
		// Projection
		// ==============================
		Matrix4x4 projectionMatrix =
			Matrix::MakePerspectiveFovMatrix(
				0.45f,
				static_cast<float>(kClientWidth) /
				static_cast<float>(kClientHeight),
				0.1f,
				100.0f
			);

		// ==============================
		// ViewProjection
		// ==============================
		Matrix4x4 viewProjectionMatrix =
			Matrix::Multiply(
				viewMatrix,
				projectionMatrix
			);


		// ==========================================
		// Particle更新
		// ==========================================
		particleManager.Update(
			viewMatrix,
			projectionMatrix,
			deltaTime
		);

		// SphereのWorld/WVPだけは手続き生成側で更新する。
		wvpDataSphere->World = worldMatrixSphere;
		wvpDataSphere->WVP = Matrix::Multiply(worldMatrixSphere, viewProjectionMatrix);

		// 描画ON/OFFと岩破壊状態、モデル共有デモの隔離設定を維持する。
		objectPlane.SetVisible(!isolateModelDemo && isDrawPlane);
		objectBlock.SetVisible(!isolateModelDemo && isBlockIntact);
		objectTeapot.SetVisible(isDrawTeapot);
		objectBunny.SetVisible(isDrawBunny);
		objectFence.SetVisible(!isolateModelDemo && isDrawFence);
		objectMultiMesh.SetVisible(!isolateModelDemo && isDrawMultiMesh);
		objectMultiMaterial.SetVisible(!isolateModelDemo && isDrawMultiMaterial);
		objectSuzanne.SetVisible(!isolateModelDemo && isDrawSuzanne);

		// World・WVP・MaterialのGPU転送はObject3dが担当する。
		for (const auto& entry : objects) {
			entry.object->SetMaterial(entry.object == &objectSuzanne
				? suzanneMaterial : objectMaterial);
			entry.object->Update(viewProjectionMatrix);
		}

#ifdef USE_IMGUI
		// 更新済みの実際のWorldを表示する。同じウィンドウへ追記してからRenderする。
		if (ImGui::Begin("Model Inspector")) {
			ImGui::SeparatorText("Live model sharing");
			const Model* modelA = modelManager.GetModel(objectTeapot.GetModelHandle());
			const Model* modelB = modelManager.GetModel(objectBunny.GetModelHandle());
			const auto vbA = modelA ? modelA->GetVertexBufferView().BufferLocation : 0;
			const auto vbB = modelB ? modelB->GetVertexBufferView().BufferLocation : 0;
			ImGui::Text("A handle: %u / B handle: %u",
				objectTeapot.GetModelHandle(), objectBunny.GetModelHandle());
			ImGui::Text("Same Model: %s", modelA && modelA == modelB ? "YES" : "NO");
			ImGui::Text("Shared vertex buffer: %s", vbA && vbA == vbB ? "YES" : "NO");
			ImGui::Text("Separate World storage: %s",
				&objectTeapot.GetWorldMatrix() != &objectBunny.GetWorldMatrix() ? "YES" : "NO");
			if (ImGui::TreeNode("GPU vertex buffer details")) {
				ImGui::Text("A: 0x%llX (%u vertices)",
					static_cast<unsigned long long>(vbA), modelA ? modelA->GetVertexCount() : 0u);
				ImGui::Text("B: 0x%llX (%u vertices)",
					static_cast<unsigned long long>(vbB), modelB ? modelB->GetVertexCount() : 0u);
				ImGui::TreePop();
			}
			const auto drawWorld = [](const char* label, const Object3d& object) {
				const Matrix4x4& world = object.GetWorldMatrix();
				if (ImGui::CollapsingHeader(label, ImGuiTreeNodeFlags_DefaultOpen)) {
					ImGui::Text("World position: %.2f, %.2f, %.2f", world.m[3][0], world.m[3][1], world.m[3][2]);
					for (int row = 0; row < 4; ++row) {
						ImGui::Text("%8.3f %8.3f %8.3f %8.3f",
							world.m[row][0], world.m[row][1], world.m[row][2], world.m[row][3]);
					}
				}
				};
			drawWorld("Object A World Matrix", objectTeapot);
			drawWorld("Object B World Matrix", objectBunny);
		}
		ImGui::End();
#endif
		// UI構築を完了し、描画データを確定する。
		imguiManager.EndFrame();

		// ビューポートとシザーは共通設定。
		commandList->RSSetViewports(1, &viewport);
		commandList->RSSetScissorRects(1, &scissorRect);
		const auto lightAddress = directionalLightResource->GetGPUVirtualAddress();

		// Sphereは手続き生成モデルのため、従来の描画を維持する。
		if (!isolateModelDemo && isDrawSphere) {
			object3dCommon.PreDraw(commandList);
			commandList->IASetVertexBuffers(0, 1, &vertexBufferViewSphere);
			commandList->IASetIndexBuffer(nullptr);
			commandList->SetGraphicsRootConstantBufferView(0, materialResource->GetGPUVirtualAddress());
			commandList->SetGraphicsRootConstantBufferView(1, wvpResourceSphere->GetGPUVirtualAddress());
			commandList->SetGraphicsRootDescriptorTable(2,
				useModelTexture ? textureSrvHandleGPU2 : textureSrvHandleGPU);
			commandList->SetGraphicsRootConstantBufferView(3, lightAddress);
			commandList->DrawInstanced(kVertexCount, 1, 0, 0);
		}

		// 全OBJを共通のDrawで描画。モデル形式に応じたPSO・SRVはObject3dが設定。
		for (const auto& entry : objects) {
			entry.object->Draw(commandList, lightAddress);
		}
		// UVなしモデルの後も、従来の通常3D設定へ戻す。
		object3dCommon.PreDraw(commandList);
		// ==========================================
		// ParticleManagerによる描画
		// ==========================================

		// ========================================
		// 岩破壊Particle描画
		// ========================================
		if (!isolateModelDemo) {
			particleManager.Draw(
				commandList,
				vertexBufferViewPlane,
				modelPlane.GetVertexCount(),
				textureSrvHandleGPURock
			);



			// ========================================
			// Sprite描画
			// ========================================

			// 共通のライトリソース
			const D3D12_GPU_VIRTUAL_ADDRESS spriteLightAddress =
				directionalLightResource->GetGPUVirtualAddress();

			// Sprite1の描画
			sprite.Draw(
				commandList,
				spriteLightAddress
			);

			// Sprite2の描画
			sprite2.Draw(
				commandList,
				spriteLightAddress
			);

			// Sprite3の描画
			sprite3.Draw(
				commandList,
				spriteLightAddress
			);
		}



		// 3D・Sprite・Particleの後に、同じSRVヒープでUIを重ねる。
		// 非Debug構成ではDrawは何もしない。
		imguiManager.Draw(commandList);

		// 描画後処理はDirectXCommonへ集約
		if (!dxCommon.PostDraw()) {
			assert(false && "DirectXCommon::PostDraw failed");
			break;
		}

		// 60FPSを超えないように待機（Presentの垂直同期とも併用）
		frameRateController.EndFrame();

	}


	// 最後に投入した描画命令までGPUの処理完了を待機する。
	// PostDrawのSignalに失敗した場合も、古いFence値だけで判断しない。
	const bool finalGpuCompleted =
		dxCommon.SignalAndWait();

	assert(finalGpuCompleted);

	if (!finalGpuCompleted) {

		OutputDebugStringA(
			"[DirectX] Final GPU wait failed.\n"
		);

		// GPUの安全な完了を確認できない場合、使用中かもしれない
		// SRVやリソースを通常の終了処理で解放しない。
		std::abort();
	}

	// GPU完了後、共有SRVヒープやウィンドウの破棄より先に終了する。
	// 終了中のWindowsメッセージがImGuiへ届かないよう先に登録を解除する。
	winApp.SetImGuiManager(nullptr);
	imguiManager.Finalize();

	// ==============================
	// 終了処理
	// ==============================

	//XAudio2解放
	xAudio2.Reset();
	//音声データ解放
	SoundUnload(&soundData1);

	// FenceEventはDirectXCommon::Finalize()で解放

	modelManager.Finalize();
	textureManager.Finalize();
	srvManager.Finalize();
	Log(logStream, "Application End");
	dxCommon.Finalize();

	// DirectX12/DXCのCOMオブジェクトはComPtrがスコープ終了時に解放する。
	// rawポインタのaliasに対してRelease()を呼ばない。

	input->Finalize();

	delete input;
	input = nullptr;

	winApp.Finalize();

	CoUninitialize();

	return 0;
}

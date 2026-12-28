#include <d3d12sdklayers.h>
// Own-process renderer lifecycle check. Never opens or modifies Minecraft.
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <wincodec.h>
#include "probe_api.hpp"
#include <chrono>
#include <cstdio>
#include <string>
#include <fstream>
using Microsoft::WRL::ComPtr;
namespace {
struct Graphics {
 bool dx12=false;
 ComPtr<IDXGISwapChain> swap;
 ComPtr<ID3D11Device> device11;
 ComPtr<ID3D11DeviceContext> context11;
 ComPtr<ID3D11RenderTargetView> target11;
 ComPtr<ID3D12Device> device12;
 ComPtr<ID3D12CommandQueue> queue;
 ComPtr<IDXGISwapChain3> chain;
 ComPtr<ID3D12DescriptorHeap> heap;
 ComPtr<ID3D12Resource> buffers[2];
 ComPtr<ID3D12CommandAllocator> allocator;
 ComPtr<ID3D12GraphicsCommandList> command;
 ComPtr<ID3D12Fence> fence;
 HANDLE event{};
 UINT64 fenceValue=0;
};
// Export our own renderer's backbuffer, not a desktop or third-party window.
bool SaveOwnFrame(Graphics& g){
 if(g.dx12)return false;ComPtr<ID3D11Resource> resource;g.target11->GetResource(&resource);ComPtr<ID3D11Texture2D> source;if(FAILED(resource.As(&source)))return false;
 D3D11_TEXTURE2D_DESC desc{};source->GetDesc(&desc);desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;ComPtr<ID3D11Texture2D> staging;if(FAILED(g.device11->CreateTexture2D(&desc,nullptr,&staging)))return false;g.context11->CopyResource(staging.Get(),source.Get());D3D11_MAPPED_SUBRESOURCE mapped{};if(FAILED(g.context11->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)))return false;
 HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);bool ok=false;{ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmap> bitmap;ComPtr<IWICStream> stream;ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IWICFormatConverter> convert;
 if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))&&SUCCEEDED(factory->CreateBitmapFromMemory(desc.Width,desc.Height,GUID_WICPixelFormat32bppRGBA,mapped.RowPitch,mapped.RowPitch*desc.Height,(BYTE*)mapped.pData,&bitmap))&&SUCCEEDED(factory->CreateStream(&stream))&&SUCCEEDED(stream->InitializeFromFilename(L"menu-review.png",GENERIC_WRITE))&&SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder))&&SUCCEEDED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache))&&SUCCEEDED(encoder->CreateNewFrame(&frame,nullptr))&&SUCCEEDED(frame->Initialize(nullptr))&&SUCCEEDED(frame->SetSize(desc.Width,desc.Height))){auto format=GUID_WICPixelFormat32bppBGRA;if(SUCCEEDED(frame->SetPixelFormat(&format))&&SUCCEEDED(factory->CreateFormatConverter(&convert))&&SUCCEEDED(convert->Initialize(bitmap.Get(),format,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(frame->WriteSource(convert.Get(),nullptr))&&SUCCEEDED(frame->Commit())&&SUCCEEDED(encoder->Commit()))ok=true;}}
 if(SUCCEEDED(com))CoUninitialize();g.context11->Unmap(staging.Get(),0);return ok;
}
bool Present(Graphics& g,bool present1=false){
 MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
 const float color[4]={.07f,.06f,.09f,1};
 if(!g.dx12){
  auto target=g.target11.Get();g.context11->OMSetRenderTargets(1,&target,nullptr);g.context11->ClearRenderTargetView(target,color);
 }else{
  auto index=g.chain->GetCurrentBackBufferIndex();if(index>=2)return true;
  if(FAILED(g.allocator->Reset())||FAILED(g.command->Reset(g.allocator.Get(),nullptr)))return false;
  D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;barrier.Transition.pResource=g.buffers[index].Get();barrier.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;barrier.Transition.StateBefore=D3D12_RESOURCE_STATE_PRESENT;barrier.Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
  g.command->ResourceBarrier(1,&barrier);auto cpu=g.heap->GetCPUDescriptorHandleForHeapStart();cpu.ptr+=index*g.device12->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
  g.command->ClearRenderTargetView(cpu,color,0,nullptr);
  barrier.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;barrier.Transition.StateAfter=D3D12_RESOURCE_STATE_PRESENT;
  g.command->ResourceBarrier(1,&barrier);if(FAILED(g.command->Close()))return false;
  ID3D12CommandList* lists[]={g.command.Get()};g.queue->ExecuteCommandLists(1,lists);
  if(FAILED(g.queue->Signal(g.fence.Get(),++g.fenceValue)))return false;
  if(g.fence->GetCompletedValue()<g.fenceValue&&(FAILED(g.fence->SetEventOnCompletion(g.fenceValue,g.event))||WaitForSingleObject(g.event,3000)!=WAIT_OBJECT_0))return false;
 }
 if(present1){
  ComPtr<IDXGISwapChain1> chain;DXGI_PRESENT_PARAMETERS args{};
  return SUCCEEDED(g.swap.As(&chain))&&SUCCEEDED(chain->Present1(1,0,&args));
 }
 return SUCCEEDED(g.swap->Present(1,0));
}
bool GpuIdle(Graphics& g){
 ++g.fenceValue;
 if(FAILED(g.queue->Signal(g.fence.Get(),g.fenceValue)))return false;
 if(g.fence->GetCompletedValue()>=g.fenceValue)return true;
 if(FAILED(g.fence->SetEventOnCompletion(g.fenceValue,g.event)))return false;
 return WaitForSingleObject(g.event,3000)==WAIT_OBJECT_0;
}
bool ReleaseTargets(Graphics& g){
 if(!g.dx12){g.context11->ClearState();g.target11.Reset();return true;}
 if(!GpuIdle(g))return false;
 g.command.Reset();g.allocator.Reset();g.heap.Reset();
 for(auto& buffer:g.buffers)buffer.Reset();
 return true;
}
bool CreateTargets(Graphics& g){
 if(!g.dx12){
  ComPtr<ID3D11Texture2D> buffer;
  if(FAILED(g.swap->GetBuffer(0,IID_PPV_ARGS(&buffer))))return false;
  return SUCCEEDED(g.device11->CreateRenderTargetView(buffer.Get(),nullptr,&g.target11));
 }
 D3D12_DESCRIPTOR_HEAP_DESC heap{};heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;heap.NumDescriptors=2;
 if(FAILED(g.device12->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&g.heap))))return false;
 auto cpu=g.heap->GetCPUDescriptorHandleForHeapStart();
 for(int i=0;i<2;++i){if(FAILED(g.swap->GetBuffer(i,IID_PPV_ARGS(&g.buffers[i]))))return false;g.device12->CreateRenderTargetView(g.buffers[i].Get(),nullptr,cpu);cpu.ptr+=g.device12->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);}
 if(FAILED(g.device12->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&g.allocator))))return false;
 if(FAILED(g.device12->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,g.allocator.Get(),nullptr,IID_PPV_ARGS(&g.command))))return false;
 return SUCCEEDED(g.command->Close());
}
bool InitDx11(Graphics& g,HWND hwnd){
 DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=2;desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.OutputWindow=hwnd;desc.SampleDesc.Count=1;desc.Windowed=TRUE;
 for(auto driver:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}){
  if(SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr,driver,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&g.swap,&g.device11,nullptr,&g.context11))){
   if(driver==D3D_DRIVER_TYPE_WARP)std::puts("Probe: DX11 software adapter");
   return CreateTargets(g);
  }
 }
 return false;
}
// The flip model takes one swap chain at a time for a window: a second one is refused while a back buffer of the first is held.
bool CreateChain12(Graphics& g,HWND hwnd){
 ComPtr<IDXGIFactory4> factory;if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))return false;
 DXGI_SWAP_CHAIN_DESC1 desc{};desc.Width=1104;desc.Height=641;desc.BufferCount=2;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
 ComPtr<IDXGISwapChain1> first;if(FAILED(factory->CreateSwapChainForHwnd(g.queue.Get(),hwnd,&desc,nullptr,nullptr,&first)))return false;
 return SUCCEEDED(first.As(&g.swap))&&SUCCEEDED(first.As(&g.chain))&&CreateTargets(g);
}
bool InitDx12(Graphics& g,HWND hwnd){
 if(FAILED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&g.device12)))){
  ComPtr<IDXGIFactory4> software;ComPtr<IDXGIAdapter> adapter;
  if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&software)))||FAILED(software->EnumWarpAdapter(IID_PPV_ARGS(&adapter)))||
     FAILED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&g.device12))))return false;
  std::puts("Probe: DX12 software adapter");
 }
 D3D12_COMMAND_QUEUE_DESC queue{};if(FAILED(g.device12->CreateCommandQueue(&queue,IID_PPV_ARGS(&g.queue))))return false;
 if(!CreateChain12(g,hwnd))return false;
 if(FAILED(g.device12->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&g.fence))))return false;
 g.event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 return g.event!=nullptr;
}
using PresentFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
// Stands in for an overlay such as RivaTuner Statistics Server, in this process only. Its jump is at Present before Nickel
// arrives, and it writes the original bytes back around each call of the original function: a jump that was put there
// after its own is wiped by the first frame.
struct ForeignOverlay {
 BYTE* function{};BYTE original[5]{},jump[5]{},after[5]{};unsigned calls=0;   // after: what it leaves at Present when a call is done
 void** entries[4]{};void* methods[4]{};   // the swap chain method table as it is without Nickel
 bool Write(const BYTE* bytes){
  DWORD before{};if(!VirtualProtect(function,5,PAGE_EXECUTE_READWRITE,&before))return false;
  memcpy(function,bytes,5);VirtualProtect(function,5,before,&before);
  return FlushInstructionCache(GetCurrentProcess(),function,5)!=FALSE;
 }
 bool Holds(const BYTE* bytes)const{return !memcmp(function,bytes,5);}
 bool TableUntouched()const{for(int i=0;i<4;++i)if(*entries[i]!=methods[i])return false;return true;}
 bool TableTaken()const{for(int i=0;i<4;++i)if(*entries[i]==methods[i])return false;return true;}
 bool Install(IDXGISwapChain* swap,PresentFn replacement){
  ComPtr<IDXGISwapChain3> chain;if(FAILED(swap->QueryInterface(IID_PPV_ARGS(&chain))))return false;
  const auto table=*(void***)swap,later=*(void***)chain.Get();   // Present, ResizeBuffers, Present1, ResizeBuffers1
  entries[0]=table+8;entries[1]=table+13;entries[2]=later+22;entries[3]=later+39;for(int i=0;i<4;++i)methods[i]=*entries[i];
  function=(BYTE*)methods[0];memcpy(original,function,5);
  // The jump has a 32-bit distance, so a page close to the function holds a second jump to the full address.
  BYTE* page=nullptr;const auto base=(ULONG_PTR)function&~(ULONG_PTR)0xffff;
  for(ULONG_PTR back=0x10000;!page&&back<0x40000000;back+=0x10000)page=(BYTE*)VirtualAlloc((void*)(base-back),4096,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
  if(!page)return false;
  const BYTE absolute[6]={0xff,0x25,0,0,0,0};memcpy(page,absolute,6);memcpy(page+6,&replacement,sizeof(replacement));FlushInstructionCache(GetCurrentProcess(),page,14);
  const int distance=(int)(page-(function+5));jump[0]=0xe9;memcpy(jump+1,&distance,4);memcpy(after,jump,5);
  return Write(jump);
 }
} foreign;
HRESULT STDMETHODCALLTYPE ForeignPresent(IDXGISwapChain* swap,UINT interval,UINT flags){
 ++foreign.calls;foreign.Write(foreign.original);
 const HRESULT result=((PresentFn)foreign.function)(swap,interval,flags);
 foreign.Write(foreign.after);return result;
}
using StateFn=BOOL(WINAPI*)(NickelProbeState*);
struct Check {
 HWND hwnd{};bool dx12=false,visible=false,review=false,panels=false,menuKey=false,motion=false,bright=false,motionVerified=false;ULONGLONG started=0;
 bool hookLoss=false,newChain=false,streamHide=false,leftClean=true;   // checks of their own, between the first drawn menu and the resize
 Graphics g;HMODULE dll{};HANDLE ready{};StateFn getState{};
 std::wstring readyName,settingsPath;
 unsigned presents=0;ULONGLONG framesBefore=0,framesAfter=0;HRESULT resizeResult=E_FAIL;
 bool observed=false,opened=false,drawn=false,resized=false,clearedAfterResize=false,reinitialized=false,reopened=false,framesAdvanced=false,menuReopened=false,stopped=false,clearedAfterStop=false,gpuDrained=true;
 std::string failure;
 ~Check(){if(ready)CloseHandle(ready);if(g.event)CloseHandle(g.event);if(hwnd)DestroyWindow(hwnd);}
 DWORD budget()const{return review?180000:visible?60000:8000;}
 DWORD phase()const{return visible?20000:hookLoss?10000:5000;}
 bool ReadyNow()const{return ready&&WaitForSingleObject(ready,0)==WAIT_OBJECT_0;}
 bool Frame(){if(!Present(g))return Fail("present","host frame submission or GPU wait failed");++presents;return true;}
 bool State(NickelProbeState& s){s=NickelProbeState{};s.size=sizeof(s);s.version=NickelProbeStateVersion;return getState&&getState(&s)!=FALSE;}
 bool Call(const char* name){if(!dll)return false;auto fn=(BOOL(*)())GetProcAddress(dll,name);return fn&&fn()!=FALSE;}
 bool Fail(const char* stage,const char* detail){if(failure.empty())failure=std::string(stage)+": "+detail;printf("FAIL %s - %s\n",stage,detail);fflush(stdout);return false;}
 void Mark(const char* stage,bool ok){if(ok){printf("PASS %s\n",stage);fflush(stdout);}}
 bool WaitReady(const char* stage,DWORD ms){
  auto deadline=GetTickCount64()+ms;
  while(GetTickCount64()<deadline){if(!Frame())return false;if(!ready)ready=OpenEventW(SYNCHRONIZE,FALSE,readyName.c_str());if(ReadyNow())return true;Sleep(10);}
  return Fail(stage,"ready event not signaled within budget");
 }
 bool WaitDrawn(){
  NickelProbeState s{};auto deadline=GetTickCount64()+phase();
  while(GetTickCount64()<deadline){if(!Frame())return false;if(State(s)&&s.rendererReady&&s.menuOpen&&s.submittedFrames>0){framesBefore=s.submittedFrames;return true;}Sleep(10);}
  return Fail("menu_drawn","menuOpen with submittedFrames>0 not observed within budget");
 }
 bool WaitAdvanced(){
  NickelProbeState s{};auto deadline=GetTickCount64()+phase();
  while(GetTickCount64()<deadline){if(!Frame())return false;if(State(s)){framesAfter=s.submittedFrames;if(s.menuOpen&&s.submittedFrames>framesBefore){framesAdvanced=menuReopened=true;return true;}}Sleep(10);}
  return Fail("frames_advanced","submittedFrames did not advance past the pre-resize count with the menu open");
 }
 // review: NICKEL_REVIEW_HOLD=ms keeps the menu up longer (1500 by default, at most 60000)
 // to arrive; the frame is saved 300 ms before the end (600 ms after the start by default)
 bool HoldVisible(){
  if(panels){
   const auto deadline=GetTickCount64()+45000;
   while(GetTickCount64()<deadline){
    wchar_t result[24]{};
    if(GetEnvironmentVariableW(L"NICKEL_PROBE_PANELS_DONE",result,24)){
     printf("PASS %d module panels drawn\n",_wtoi(result));
     return _wtoi(result)>0;
    }
    if(!Frame())return false;
   }
   return Fail("panels","not all module panels were drawn");
  }
  if(!visible&&!review)return true;
  DWORD hold=review?1500:10000,saveAt=600;{wchar_t text[16]{};if(review&&GetEnvironmentVariableW(L"NICKEL_REVIEW_HOLD",text,16)){const DWORD ms=(DWORD)_wtoi(text);if(ms>=1000){hold=ms>60000?60000:ms;saveAt=hold-300;}}}
  auto start=GetTickCount64();auto deadline=start+hold;bool saved=false;
  while(GetTickCount64()<deadline){if(!Frame())return false;if(review&&!saved&&GetTickCount64()-start>saveAt)saved=SaveOwnFrame(g);Sleep(10);}
  if(review&&!visible&&!saved)return Fail("snapshot","The offscreen image could not be saved. Use DX11 for snapshots.");
  return true;
 }
 bool DoResize(){
  if(!ReleaseTargets(g))return Fail("resize_release","host backbuffer release failed");
  // DX12: ResizeBuffers1, the path Minecraft takes when its window regains focus.
  if(g.dx12){ComPtr<IDXGISwapChain3> chain3;UINT masks[2]{0,0};IUnknown* queues[2]{g.queue.Get(),g.queue.Get()};
   resizeResult=SUCCEEDED(g.swap->QueryInterface(IID_PPV_ARGS(&chain3)))?chain3->ResizeBuffers1(2,800,600,DXGI_FORMAT_UNKNOWN,0,masks,queues):E_NOINTERFACE;}
  else resizeResult=g.swap->ResizeBuffers(0,800,600,DXGI_FORMAT_UNKNOWN,0);
  resized=SUCCEEDED(resizeResult);
  if(!resized)return Fail("resize_buffers","ResizeBuffers returned an error");
  if(!CreateTargets(g))return Fail("resize_rebuild","host backbuffer rebuild failed");
  NickelProbeState s{};
  clearedAfterResize=!ReadyNow()&&(State(s)&&!s.rendererReady&&!s.menuOpen);
  if(!clearedAfterResize)return Fail("resize_state","ready event or renderer state still set before the next Present");
  return true;
 }
 bool checkMinimized=false;
 // Change the minimized style only on our hidden probe, never the active desktop window.
 bool MeasureMinimized(){
  const auto style=GetWindowLongPtrW(hwnd,GWL_STYLE);
  if(visible||IsIconic(hwnd))return Fail("minimized","expected a hidden test window");
  auto sample=[&](const char* stage){
   using namespace std::chrono;
   if(!Frame())return false;
   const auto start=steady_clock::now();
   for(int i=0;i<10;++i){
    if(!Present(g,(i&1)!=0))return false;
    ++presents;
   }
   const double sec=duration<double>(steady_clock::now()-start).count();
   std::printf("PACING %s: %.3f s, %.2f fps\n",stage,sec,10.0/sec);
   return true;
  };
  if(GetForegroundWindow()==hwnd||!sample("unfocused"))return Fail("minimized","unfocused baseline failed");
  SetWindowLongPtrW(hwnd,GWL_STYLE,style|WS_MINIMIZE);
  const bool measured=IsIconic(hwnd)&&sample("minimized");
  SetWindowLongPtrW(hwnd,GWL_STYLE,style);
  return (measured&&!IsIconic(hwnd)&&GetForegroundWindow()!=hwnd&&sample("restored-unfocused"))||Fail("minimized","window state or present failed");
 }
 bool Shutdown(){
  gpuDrained=!g.dx12||!g.queue.Get()||!g.fence.Get()||!g.event||GpuIdle(g);
  if(!gpuDrained)Fail("gpu_idle","host DX12 queue did not drain before stop");
  stopped=Call("NickelProbeStop");
  if(!stopped)return Fail("shutdown","NickelProbeStop rejected");
  NickelProbeState s{};
  clearedAfterStop=!ReadyNow()&&(State(s)&&!s.rendererReady&&!s.menuOpen);
  if(!clearedAfterStop)return Fail("shutdown_state","ready event or renderer state still set after stop");
  return true;
 }
 // Exercise the real key message path in our own window, including a launcher-side rebind.
 bool KeyCycle(){
  auto key=[&](WPARAM vk,int scan,bool open){
   const LPARAM code=1|(scan<<16);
   SendMessageW(hwnd,WM_KEYDOWN,vk,code);
   SendMessageW(hwnd,WM_KEYUP,vk,code|(3LL<<30));
   NickelProbeState state{};
   return Frame()&&State(state)&&bool(state.menuOpen)==open;
  };
  if(!key(VK_SHIFT,0x2a,false)||!key(VK_SHIFT,0x36,true)||!key(VK_SHIFT,0x36,false))
   return Fail("menu_key","left and right Shift did not behave independently");
  Mark("right_shift_open_and_close",true);
  // A return to the game and a key press can arrive before another Present.
  SendMessageW(hwnd,WM_KILLFOCUS,0,0);
  SendMessageW(hwnd,WM_SETFOCUS,0,0);
  if(!key(VK_SHIFT,0x36,true)||!key(VK_SHIFT,0x36,false))
   return Fail("menu_key","the previous focus loss cancelled a newer menu request");
  Mark("right_shift_after_refocus",true);
  SendMessageW(hwnd,WM_KEYDOWN,VK_SHIFT,1|(0x36<<16));
  SendMessageW(hwnd,WM_KEYUP,VK_SHIFT,1|(0x36<<16)|(3LL<<30));
  SendMessageW(hwnd,WM_KILLFOCUS,0,0);
  NickelProbeState lost{};
  if(!Frame()||!State(lost)||lost.menuOpen)return Fail("menu_key","a later focus loss must win");
  SendMessageW(hwnd,WM_SETFOCUS,0,0);
  Mark("later_focus_loss_closes",true);
  if(!WritePrivateProfileStringW(L"menu",L"menu-key",L"F8",settingsPath.c_str())||
     !WritePrivateProfileStringW(L"menu",L"menu-key-code",L"119",settingsPath.c_str()))
   return Fail("menu_key","could not change the test setting");
  const auto until=GetTickCount64()+1100;
  while(GetTickCount64()<until){if(!Frame())return false;Sleep(15);}
  if(!key(VK_SHIFT,0x36,false)||!key(VK_F8,0x42,true))
   return Fail("menu_key","launcher rebind was ignored until the renderer restarted");
  Mark("live_rebind",true);
  return true;
 }
 void Timed(const char* stage,const char* what,ULONGLONG ms){printf("PASS %s - %s %llu ms\n",stage,what,ms);fflush(stdout);}
 // Frames until the menu has faded in: from then on every frame that Nickel handles draws something.
 bool Settle(){for(const auto until=GetTickCount64()+600;GetTickCount64()<until;)if(!Frame())return false;NickelProbeState s{};if(State(s))framesBefore=s.submittedFrames;return true;}
 // ---- Another overlay wipes Nickel's jump at Present
 const NickelFrameBeat* beat{};ULONGLONG wipedAt=0;BYTE nickelJump[5]{};
 // Nickel puts its jump over the one of the other overlay. No frame is presented before that, so the first one meets both.
 bool WaitHooked(){
  const auto deadline=GetTickCount64()+budget();
  while(foreign.Holds(foreign.jump)){if(GetTickCount64()>deadline)return Fail("hooked","Nickel put no jump at Present");Sleep(10);}
  memcpy(nickelJump,foreign.function,5);return true;
 }
 bool HookWiped(){
  const auto mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,(L"Local\\NickelOverlay.Frame."+std::to_wstring(GetCurrentProcessId())).c_str());
  if(mapping)beat=(const NickelFrameBeat*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,sizeof(NickelFrameBeat));
  if(!beat||beat->size!=24||beat->version!=1||!beat->lastFrame||beat->hookPath)return Fail("hook_wiped","the first frame was not noted for the launcher");
  if(!foreign.Holds(foreign.jump))return Fail("hook_wiped","Nickel's jump is still at Present");
  wipedAt=GetTickCount64();const auto last=beat->lastFrame;NickelProbeState s{};
  for(int i=0;i<5;++i){Sleep(20);if(!Frame())return false;}
  return (State(s)&&!s.menuOpen&&beat->lastFrame==last&&foreign.TableUntouched())||Fail("hook_wiped","a frame still reached Nickel");
 }
 bool DrawnOnce(const char* stage,unsigned frames,bool present1=false){
  NickelProbeState before{},after{};const unsigned calls=foreign.calls;if(!State(before))return Fail(stage,"no state");
  for(unsigned i=0;i<frames;++i){if(!Present(g,present1))return Fail(stage,"present failed");++presents;}
  if(!State(after)||after.submittedFrames-before.submittedFrames!=frames)return Fail(stage,"a frame was not drawn exactly once");
  return foreign.calls-calls==(present1?0:frames)||Fail(stage,"the other overlay was not called once for each frame");
 }
 // The menu is on the screen again, so Nickel has found its other way in.
 bool FramesBack(){
  Timed("frames_back","drawn again after",GetTickCount64()-wipedAt);
  if(!foreign.TableTaken())return Fail("method_table","not all four methods come from the method table");
  if(beat->hookPath!=1||GetTickCount64()-(ULONGLONG)beat->lastFrame>1000)return Fail("frame_beat","the launcher is not told about the frames");
  if(!Settle()||!DrawnOnce("table_present",10))return false;
  Mark("table_present",true);
  // Nickel's jump at Present1 was never touched: such a frame meets both ways in.
  if(!DrawnOnce("both_ways_present1",5,true))return false;
  // The same at Present, for an overlay that leaves Nickel's jump there after all.
  memcpy(foreign.after,nickelJump,5);const bool once=Frame()&&foreign.Holds(nickelJump)&&DrawnOnce("both_ways_present",5);
  memcpy(foreign.after,foreign.jump,5);if(!once)return Fail("both_ways_present","Nickel's jump could not be put back");
  Mark("both_ways_drawn_once",true);
  return Settle();
 }
 // ---- The window gets another swap chain
 bool ReplaceChain(){
  if(!Settle())return false;
  if(!g.dx12){
   // Two swap chains can live on this window. While both are presented in turn, Nickel has to stay on the first one.
   ComPtr<IDXGIDevice> device;ComPtr<IDXGIAdapter> adapter;ComPtr<IDXGIFactory> factory;ComPtr<IDXGISwapChain> second;DXGI_SWAP_CHAIN_DESC desc{};
   if(FAILED(g.swap->GetDesc(&desc))||FAILED(g.device11.As(&device))||FAILED(device->GetAdapter(&adapter))||FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))||
      FAILED(factory->CreateSwapChain(g.device11.Get(),&desc,&second)))return Fail("new_swap_chain","second swap chain not created");
   NickelProbeState before{},after{};unsigned turns=0;if(!State(before))return Fail("two_swap_chains","no state");
   for(const auto until=GetTickCount64()+1500;GetTickCount64()<until;++turns)if(!Frame()||FAILED(second->Present(1,0)))return Fail("two_swap_chains","present failed");
   if(!State(after)||!after.menuOpen||after.submittedFrames-before.submittedFrames!=turns)return Fail("two_swap_chains","Nickel did not stay on the first swap chain");
   Mark("two_swap_chains",true);
   if(!ReleaseTargets(g))return Fail("new_swap_chain","host backbuffer release failed");
   g.swap=second;if(!CreateTargets(g))return Fail("new_swap_chain","host backbuffer rebuild failed");
  }else{
   // A resize makes Nickel let go of the back buffers; then the old chain can go away.
   if(!ReleaseTargets(g)||FAILED(g.swap->ResizeBuffers(0,0,0,DXGI_FORMAT_UNKNOWN,0)))return Fail("new_swap_chain","host backbuffer release failed");
   const void* const old=g.swap.Get();g.chain.Reset();g.swap.Reset();
   if(!CreateChain12(g,hwnd))return Fail("new_swap_chain","second swap chain not created, a back buffer of the first may still be held");
   std::printf("Probe: the new swap chain has %s address\n",g.swap.Get()==old?"the old":"another");
  }
  NickelProbeState s{};if(!State(s)||!Call("NickelProbeOpenMenu"))return Fail("new_swap_chain","no state");
  const auto drawnBefore=s.submittedFrames;const auto start=GetTickCount64();
  while(GetTickCount64()-start<phase()){
   if(!Frame())return false;
   if(State(s)&&s.rendererReady&&s.menuOpen&&s.submittedFrames>drawnBefore){Timed("new_swap_chain","drawn on after",GetTickCount64()-start);return Settle();}
   Sleep(10);
  }
  return Fail("new_swap_chain","nothing was drawn on the new swap chain");
 }
 // ---- Stream Hide: the window that no capture shows. Words of the autotest file switch the module on and make the overlay
 // take this hidden window for the one in front ("do:focus=1").
 bool Word(const char* text){
  const std::wstring file=settingsPath.substr(0,settingsPath.find_last_of(L'\\'))+L"\\port70-set",part=file+L".part";
  {std::ofstream out(part.c_str(),std::ios::trunc);out<<text;if(!out.flush())return Fail("stream_hide","could not write the test words");}
  return MoveFileExW(part.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING)||Fail("stream_hide","could not write the test words");
 }
 static HWND Cover(){
  HWND found{};
  EnumWindows([](HWND window,LPARAM out)->BOOL{
   DWORD pid{};wchar_t name[16]{};GetWindowThreadProcessId(window,&pid);
   if(pid!=GetCurrentProcessId()||!GetClassNameW(window,name,16)||_wcsicmp(name,L"Static"))return TRUE;
   *(HWND*)out=window;return FALSE;
  },(LPARAM)&found);
  return found;
 }
 static bool Covered(){const HWND cover=Cover();return cover&&IsWindowVisible(cover);}
 // Five frames in a row that are all drawn with the window on the screen, or not at all without it. With `either` the
 // interface may go on drawing something (a message on the screen): then the window has to stay with it.
 bool WaitCover(const char* stage,bool shown,bool either=false){
  bool match=false,covered=false;const auto start=GetTickCount64();
  while(GetTickCount64()-start<phase()){
   NickelProbeState before{},after{};if(!State(before))return Fail(stage,"no state");
   for(int i=0;i<5;++i)if(!Frame())return false;
   covered=Covered();if(!State(after))return Fail(stage,"no state");
   match=after.submittedFrames-before.submittedFrames==(covered?5u:0u);if(match&&covered==shown)break;
  }
  if(!match||(covered!=shown&&!either))return Fail(stage,shown?"the interface was not drawn in its own window":"the window or the interface was still there");
  Timed(stage,covered?"window on the screen after":"nothing on the screen after",GetTickCount64()-start);return true;
 }
 bool StreamHide(){
  if(!Settle()||!Word("stream_hide")||!WaitCover("stream_hide_background",false)||!Word("do:focus=1")||!WaitCover("stream_hide_in_front",true))return false;
  DWORD affinity{};RECT shown{},client{};POINT origin{};GetWindowRect(Cover(),&shown);GetClientRect(hwnd,&client);ClientToScreen(hwnd,&origin);
  if(!GetWindowDisplayAffinity(Cover(),&affinity)||affinity!=0x11)return Fail("stream_hide_in_front","the window can be captured");
  auto close=[](LONG a,LONG b){return a-b<3&&b-a<3;};   // coordinates are rounded on a scaled screen
  if(!close(shown.left,origin.x)||!close(shown.top,origin.y)||!close(shown.right-shown.left,client.right)||!close(shown.bottom-shown.top,client.bottom))return Fail("stream_hide_in_front","the window does not lie over the game");
  if(!Word("do:focus=0")||!WaitCover("stream_hide_other_window_in_front",false)||!Word("do:focus=1")||!WaitCover("stream_hide_back_in_front",true))return false;
  NickelProbeState s{};if(State(s))framesBefore=s.submittedFrames;return true;
 }
 // After the resize and the menu: another format restarts the renderer, and the window needs a new swap chain too.
 bool StreamHideRestart(){
  if(!WaitCover("stream_hide_after_resize",true))return false;
  // The words of the test only switch the module on in memory, and the restarted interface reads the settings file.
  if(!WritePrivateProfileStringW(L"stream_hide",L"enabled",L"1",settingsPath.c_str()))return Fail("stream_hide_restart","could not write the test setting");
  if(!ReleaseTargets(g)||FAILED(g.swap->ResizeBuffers(2,800,600,DXGI_FORMAT_B8G8R8A8_UNORM,0))||!CreateTargets(g))return Fail("stream_hide_restart","host format change failed");
  return WaitReady("stream_hide_restart",phase())&&Call("NickelProbeOpenMenu")&&WaitCover("stream_hide_restart",true);
 }
 // What must be as before once Nickel has stopped.
 bool LeftClean(){
  if(hookLoss&&stopped){const bool same=foreign.TableUntouched(),written=foreign.Write(foreign.original);if(!same||!written)return Fail("method_table","an entry was not put back");Mark("method_table_put_back",true);}
  if(streamHide){for(int i=0;i<100&&Covered();++i)Sleep(10);if(Covered())return Fail("stream_hide_stop","the window stayed on the screen");}
  return true;
 }
 // Nickel's own last lines about this run, for a failed test. Each starts with its GetTickCount64.
 void PrintLog()const{
  std::ifstream log("overlay.log",std::ios::binary|std::ios::ate);const long long size=(long long)log.tellg();log.seekg(size>16384?size-16384:0);
  for(std::string line;std::getline(log,line);){if(!line.empty()&&line.back()=='\r')line.pop_back();if(_strtoui64(line.c_str(),nullptr,10)>=started)printf("overlay.log: %s\n",line.c_str());}
 }
 bool Passed()const{return observed&&opened&&drawn&&resized&&clearedAfterResize&&reinitialized&&framesAdvanced&&menuReopened&&stopped&&clearedAfterStop&&gpuDrained&&(!(motion||bright)||motionVerified)&&leftClean;}
 int Run(){
  observed=(!hookLoss||WaitHooked())&&WaitReady("ready",budget());Mark("ready",observed);
  if(observed){
   opened=menuKey?KeyCycle():Call("NickelProbeOpenMenu");if(!opened&&!menuKey)Fail("open_menu","NickelProbeOpenMenu rejected");Mark("open_menu",opened);
   if(opened&&hookLoss){opened=HookWiped();Mark("hook_wiped",opened);}
   if(opened){drawn=WaitDrawn()&&HoldVisible();Mark("menu_drawn",drawn);}
  }
  if(drawn&&checkMinimized)drawn=MeasureMinimized();
  if(drawn)drawn=(!hookLoss||FramesBack())&&(!newChain||ReplaceChain())&&(!streamHide||StreamHide());
  if(drawn&&bright){
   drawn=Call("NickelProbeMotionReady");Mark("full_bright_pixels_before_resize",drawn);
   if(!drawn)Fail("full_bright","Unexpected shadow, highlight or HUD values before resize");
  }
  if(drawn&&DoResize()){
   Mark("resize_buffers",true);
   reinitialized=WaitReady("reinitialize",phase());Mark("reinitialize",reinitialized);
   if(reinitialized){NickelProbeState s;reinitialized=State(s)&&s.rendererReady!=FALSE;if(!reinitialized)Fail("reinitialize","state.rendererReady false after the ready event");}
   if(reinitialized&&streamHide)reinitialized=WaitCover("stream_hide_menu_closed",false,true);
   if(reinitialized){
    if(menuKey){
     SendMessageW(hwnd,WM_KEYDOWN,VK_F8,1|(0x42<<16));
     SendMessageW(hwnd,WM_KEYUP,VK_F8,1|(0x42<<16)|(3LL<<30));
     reopened=true;
    }else reopened=Call("NickelProbeOpenMenu");if(!reopened)Fail("reopen_menu","NickelProbeOpenMenu rejected after resize");Mark("reopen_menu",reopened);
    if(reopened){bool advanced=WaitAdvanced();framesAdvanced=advanced;Mark("frames_advanced",advanced);}
    if(framesAdvanced&&streamHide)framesAdvanced=StreamHideRestart();
   }
  }
  if(bright){
   motionVerified=Call("NickelProbeMotionReady");Mark("full_bright_pixels_after_resize",motionVerified);
   if(!motionVerified)Fail("full_bright","Unexpected shadow, highlight or HUD values after resize");
  }else if(motion){motionVerified=Call("NickelProbeMotionReady");Mark("motion_pass_after_resize",motionVerified);if(!motionVerified)Fail("motion_blur","Motion blur shader did not draw after resize");}
  Shutdown();leftClean=LeftClean();
  if(!Passed())PrintLog();
  return Passed()?0:1;
 }
};
void Report(const Check& c,const char* path){
 char hr[16];snprintf(hr,sizeof(hr),"0x%08lX",(unsigned long)c.resizeResult);
 auto flag=[](bool v){return v?"true":"false";};
 std::ofstream out(path,std::ios::trunc);
 out<<"{\n";
 out<<" \"status\":\""<<(c.Passed()?"passed":"failed")<<"\",\n";
 out<<" \"scope\":\"own_process_only\",\n";
 out<<" \"backend\":\""<<(c.dx12?"dx12":"dx11")<<"\",\n";
 out<<" \"renderer_ready\":"<<flag(c.observed)<<",\n";
 out<<" \"menu_open_requested\":"<<flag(c.opened)<<",\n";
 out<<" \"menu_drawn\":"<<flag(c.drawn)<<",\n";
 out<<" \"submitted_frames_before_resize\":"<<c.framesBefore<<",\n";
 out<<" \"submitted_frames_after_resize\":"<<c.framesAfter<<",\n";
 out<<" \"resize_buffers_result\":\""<<hr<<"\",\n";
 out<<" \"ready_event_cleared_after_resize\":"<<flag(c.clearedAfterResize)<<",\n";
 out<<" \"renderer_reinitialized\":"<<flag(c.reinitialized)<<",\n";
 out<<" \"menu_open_requested_after_resize\":"<<flag(c.reopened)<<",\n";
 out<<" \"frames_advanced\":"<<flag(c.framesAdvanced)<<",\n";
 out<<" \"menu_reopened\":"<<flag(c.menuReopened)<<",\n";
 out<<" \"shutdown_completed\":"<<flag(c.stopped)<<",\n";
 out<<" \"state_clear_after_stop\":"<<flag(c.clearedAfterStop)<<",\n";
 out<<" \"presents\":"<<c.presents<<",\n";
 out<<" \"duration_ms\":"<<(unsigned long long)(GetTickCount64()-c.started)<<",\n";
 out<<" \"failure\":\""<<c.failure<<"\"\n";
 out<<"}\n";
 out.flush();
}
}
int wmain(int argc,wchar_t** argv){
 Check c;c.started=GetTickCount64();
 for(int i=1;i<argc;++i)if(!wcscmp(argv[i],L"--bindings-preview")){
  c.review=true;c.visible=false;
  SetEnvironmentVariableW(L"NICKEL_REVIEW_TAB",L"6");
  SetEnvironmentVariableW(L"NICKEL_REVIEW_NO_MOUSE",L"1");
 }
 for(int i=1;i<argc;++i)if(!wcscmp(argv[i],L"--background-fps"))c.checkMinimized=true;
 for(int i=1;i<argc;++i){auto arg=std::wstring(argv[i]);if(arg==L"--bright"){c.bright=true;SetEnvironmentVariableW(L"NICKEL_REVIEW_BRIGHT",L"1");}else if(arg==L"--motion"){c.motion=true;SetEnvironmentVariableW(L"NICKEL_REVIEW_MOTION",L"1");}else if(arg==L"--dx12")c.dx12=true;else if(arg==L"--visible")c.visible=true;else if(arg==L"--review"){c.visible=true;c.review=true;}else if(arg==L"--snapshot")c.review=true;else if(arg==L"--panels")c.panels=true;else if(arg==L"--menu-key")c.menuKey=true;}
 for(int i=1;i<argc;++i){const std::wstring arg=argv[i];if(arg==L"--hook-loss")c.hookLoss=true;else if(arg==L"--new-swapchain")c.newChain=true;else if(arg==L"--stream-hide")c.streamHide=c.dx12=true;}
 if(c.streamHide)SetEnvironmentVariableW(L"NICKEL_DEV_MODULES",L"1");   // the overlay then reads the words of the autotest
 // Render an account dialog with a synthetic profile into the hidden one-process backbuffer.
 for(int i=1;i<argc;++i)if(!wcscmp(argv[i],L"--account-preview")||!wcscmp(argv[i],L"--signout-preview")){
  c.review=true;c.visible=false;
  SetEnvironmentVariableW(L"NICKEL_REVIEW_ACCOUNTS",!wcscmp(argv[i],L"--signout-preview")?L"2":L"1");
  SetEnvironmentVariableW(L"NICKEL_REVIEW_NO_MOUSE",L"1");
 }
 for(int i=1;i<argc;++i)if(!wcscmp(argv[i],L"--xbox-entry-preview")){
  c.review=true;c.visible=false;
  SetEnvironmentVariableW(L"NICKEL_REVIEW_XBOX_ENTRY",L"1");
  SetEnvironmentVariableW(L"NICKEL_REVIEW_NO_MOUSE",L"1");
 }
 if(c.panels||c.menuKey||c.hookLoss||c.newChain||c.streamHide||(!c.visible&&!c.review)){
  // Use only generated test data, even when the probe runs outside CTest. The checks run side by side, so each has a folder of its own.
  const wchar_t* const check=c.hookLoss?L"loss":c.newChain?L"chain":c.streamHide?L"hide":c.menuKey?L"key":c.panels?L"panels":c.motion?L"motion":GetEnvironmentVariableW(L"NICKEL_PROBE_DEFER_RESIZE",nullptr,0)?L"deferred":L"renderer";
  wchar_t local[MAX_PATH]{};
  const auto size=GetFullPathNameW((std::wstring(L"probe-settings-")+check+(c.dx12?L"-dx12":L"-dx11")).c_str(),MAX_PATH,local,nullptr);
  if(!size||size>MAX_PATH-42)return 2;
  if(!CreateDirectoryW(local,nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return 2;
  if(!SetEnvironmentVariableW(L"APPDATA",local)||(c.panels&&!SetEnvironmentVariableW(L"NICKEL_PROBE_PANELS",L"1")))return 2;
  SetEnvironmentVariableW(L"NICKEL_PROBE_PANELS_DONE",nullptr);
  const std::wstring dir=std::wstring(local)+L"\\Nickel";
  if(!CreateDirectoryW(dir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return 2;
  c.settingsPath=dir+L"\\module-preferences.ini";
  if(c.streamHide){DeleteFileW((dir+L"\\port70-set").c_str());WritePrivateProfileStringW(L"stream_hide",nullptr,nullptr,c.settingsPath.c_str());}   // left by an earlier run
  if(c.menuKey&&(!WritePrivateProfileStringW(L"menu",L"menu-key",L"Right Shift",c.settingsPath.c_str())||
     !WritePrivateProfileStringW(L"menu",L"menu-key-code",L"161",c.settingsPath.c_str())))return 2;
  if(!WritePrivateProfileStringW(L"menu",L"language",c.dx12?L"en":L"fr",(dir+L"\\module-preferences.ini").c_str()))return 2;
 }
 c.g.dx12=c.dx12;c.readyName=L"Local\\NickelOverlay.Rendered."+std::to_wstring(GetCurrentProcessId());
 auto own=GetModuleHandleW(nullptr);
 WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=own;wc.lpszClassName=L"NickelOwnProbe";RegisterClassExW(&wc);
 // review: NICKEL_REVIEW_SIZE=WxH sets the client area (the game window size to check), e.g. 1280x720
 RECT frame{0,0,c.review?1480:1120,680};bool exact=false;{wchar_t size[32]{};int w=0,h=0;if(c.review&&GetEnvironmentVariableW(L"NICKEL_REVIEW_SIZE",size,32)&&swscanf_s(size,L"%dx%d",&w,&h)==2&&w>=320&&h>=240){frame={0,0,w,h};AdjustWindowRect(&frame,WS_OVERLAPPEDWINDOW,FALSE);exact=true;}}
 const int place=c.streamHide?-20000:exact?0:100;   // the Stream Hide window is shown for real: far outside the screen
 c.hwnd=CreateWindowExW(0,wc.lpszClassName,L"Nickel overlay renderer check",WS_OVERLAPPEDWINDOW,place,place,frame.right-frame.left,frame.bottom-frame.top,nullptr,nullptr,own,nullptr);
 int rc=2;
 if(c.hwnd){
  if(c.visible)ShowWindow(c.hwnd,SW_SHOWNOACTIVATE);   // shown without taking the keyboard from the player's window
  if((c.motion||c.bright)&&c.dx12){ComPtr<ID3D12Debug> debug;if(SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))debug->EnableDebugLayer();}
  bool gfx=c.dx12?InitDx12(c.g,c.hwnd):InitDx11(c.g,c.hwnd);
  if(gfx&&c.hookLoss&&!foreign.Install(c.g.swap.Get(),ForeignPresent)){gfx=false;c.Fail("other_overlay","its jump could not be written");}
  c.dll=LoadLibraryW(L"Nickel.Overlay.dll");
  if(c.dll)c.getState=(StateFn)GetProcAddress(c.dll,"NickelProbeGetState");
  if(gfx&&c.dll&&c.getState)rc=c.Run();
  else{
   if(!gfx)c.Fail("graphics","host device or swapchain creation failed");
   else if(!c.dll)c.Fail("load","Nickel.Overlay.dll not found beside the probe");
   else c.Fail("exports","NickelProbeGetState export missing");
   if(c.dll)c.Shutdown();
   rc=1;
  }
 }else c.Fail("window","probe window creation failed");
 Report(c,c.dx12?"probe-dx12.json":"probe-dx11.json");
 return rc;
}

// Hidden OverlayProbe fixture. Verify the composited swap chain before Present discards its pixels.
#pragma once

namespace brightprobe {
struct Pixel { unsigned char r,g,b,a; };
static_assert(sizeof(Pixel)==4);
constexpr Pixel samples[]={{18,15,23,255},{16,16,16,255},{0,0,0,255},{255,210,40,255},{18,15,23,255}};
constexpr int count=int(sizeof(samples)/sizeof(samples[0]));
bool checked=false,passed=false,barePassed=false;
float amount=0;

// Paint five flat bands. The final band is a HUD control drawn after post-processing.
void paint(bool moving){
 auto* draw=ImGui::GetForegroundDrawList();
 DXGI_SWAP_CHAIN_DESC desc{};
 if(!activeSwap||FAILED(activeSwap->GetDesc(&desc))){checked=true;passed=false;return;}
 const ImVec2 size{float(desc.BufferDesc.Width),float(desc.BufferDesc.Height)};
 auto band=[&](int i){
  const auto p=samples[i];
  draw->AddRectFilled(ImVec2(size.x*i/count,0),ImVec2(size.x*(i+1)/count,size.y),IM_COL32(p.r,p.g,p.b,p.a));
 };
 for(int i=0;i<count;++i)band(i);
 const float reprojection[16]={1,0,0,0,0,1,0,0,0,0,1,0,moving?.04f:0.f,0,0,1};
 // Check the first frame without a camera, then a stationary camera after resize.
 static const float initialWidth=size.x;
 const bool stationary=!moving&&size.x!=initialWidth;
 amount=moving?.5f:1.f;
 const bool queued=RequestPostProcess(draw,moving||stationary?reprojection:nullptr,moving||stationary?.5f:0.f,12,40,amount);
 if(!queued){checked=true;passed=false;return;}
 band(count-1);
 if(!motion.brightSeen){checked=false;passed=false;}
}

bool compare(const unsigned char* pixels,UINT w,UINT h,bool bare){
 bool match=true;
 for(int i=0;i<count;++i){
  const auto* pixel=pixels+size_t(w*(2*i+1)/(2*count))*4;
  const auto p=samples[bare?0:i];
  const float peak=std::max({p.r,p.g,p.b})/255.f;
  const float scale=!bare&&i+1==count?1.f:nickel::lighting::shadowScale(peak,bare?1.f:amount);
  const auto close=[&](unsigned char value,float expected){return std::fabs(value-expected)<=1.1f;};
  match=match&&close(pixel[0],p.r*scale)&&close(pixel[1],p.g*scale)&&close(pixel[2],p.b*scale)&&pixel[3]==255;
  if(!bare)std::printf("Full Bright %ux%u band %d -> %u %u %u %u\n",w,h,i,unsigned(pixel[0]),unsigned(pixel[1]),unsigned(pixel[2]),unsigned(pixel[3]));
 }
 return match;
}

// Copy just the middle row of the probe's own render target. No game frame reaches this code.
bool read(IDXGISwapChain* swap,bool bare){
 DXGI_SWAP_CHAIN_DESC desc{};
 if(!swap||FAILED(swap->GetDesc(&desc))||desc.BufferDesc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM)return false;
 const UINT width=desc.BufferDesc.Width,y=desc.BufferDesc.Height/2;
 if(width<count||!desc.BufferDesc.Height)return false;
 if(backend==Backend::DX11){
  ComPtr<ID3D11Texture2D> source,staging;
  if(FAILED(swap->GetBuffer(0,IID_PPV_ARGS(&source))))return false;
  D3D11_TEXTURE2D_DESC row{};
  row.Width=width;row.Height=row.MipLevels=row.ArraySize=row.SampleDesc.Count=1;
  row.Format=desc.BufferDesc.Format;row.Usage=D3D11_USAGE_STAGING;row.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  if(FAILED(device11->CreateTexture2D(&row,nullptr,&staging)))return false;
  const D3D11_BOX area{0,y,0,width,y+1,1};
  context11->CopySubresourceRegion(staging.Get(),0,0,0,0,source.Get(),0,&area);
  D3D11_MAPPED_SUBRESOURCE mapped{};
  if(FAILED(context11->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)))return false;
  const bool ok=compare(static_cast<const unsigned char*>(mapped.pData),width,desc.BufferDesc.Height,bare);
  context11->Unmap(staging.Get(),0);
  return ok;
 }
 if(currentFrameIndex>=frames.size())return false;
 auto* source=frames[currentFrameIndex].buffer.Get();
 if(!source)return false;
 const UINT align=D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;
 const UINT pitch=(4*width+align-1)&~(align-1);
 D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
 D3D12_RESOURCE_DESC row{};
 row.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;row.Width=pitch;row.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
 row.Height=row.DepthOrArraySize=row.MipLevels=row.SampleDesc.Count=1;
 ComPtr<ID3D12Resource> staging;
 ComPtr<ID3D12CommandAllocator> allocator;
 ComPtr<ID3D12GraphicsCommandList> command;
 if(FAILED(device12->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&row,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&staging)))||
    FAILED(device12->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator)))||
    FAILED(device12->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&command))))return false;
 D3D12_TEXTURE_COPY_LOCATION dst{},src{};
 dst.pResource=staging.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
 dst.PlacedFootprint.Footprint={desc.BufferDesc.Format,width,1,1,pitch};
 src.pResource=source;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
 D3D12_RESOURCE_BARRIER barrier{};
 barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
 barrier.Transition={source,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_COPY_SOURCE};
 command->ResourceBarrier(1,&barrier);
 const D3D12_BOX area{0,y,0,width,y+1,1};
 command->CopyTextureRegion(&dst,0,0,0,&src,&area);
 std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
 command->ResourceBarrier(1,&barrier);
 if(FAILED(command->Close()))return false;
 ID3D12CommandList* lists[]={command.Get()};
 queue12->ExecuteCommandLists(1,lists);
 if(!Flush12())return false;
 void* data=nullptr;
 if(FAILED(staging->Map(0,nullptr,&data)))return false;
 const bool ok=compare(static_cast<const unsigned char*>(data),width,desc.BufferDesc.Height,bare);
 D3D12_RANGE empty{};staging->Unmap(0,&empty);
 return ok;
}
} // namespace brightprobe

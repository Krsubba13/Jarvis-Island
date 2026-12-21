// Независимый оконный стенд Direct3D 11. Не входит в установщик.
// Метки времени получаем в самом стенде до Present, без участия оверлея.
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <chrono>
#include <iostream>
#include <vector>
#include <algorithm>
#include <numeric>
using Microsoft::WRL::ComPtr;
int main(){
    auto window=CreateWindowExW(0,L"STATIC",L"Jarvis Island · DXGI probe",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
        120,400,640,360,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!window)return 1;
    ShowWindow(window,SW_SHOW);SetForegroundWindow(window);
    DXGI_SWAP_CHAIN_DESC desc{};desc.OutputWindow=window;desc.Windowed=TRUE;
    desc.BufferCount=2;desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.SampleDesc.Count=1;
    desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;ComPtr<IDXGISwapChain> swap;
    if(FAILED(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,
        &desc,&swap,&device,nullptr,&context)))return 2;
    ComPtr<ID3D11Texture2D> texture;ComPtr<ID3D11RenderTargetView> target;
    if(FAILED(swap->GetBuffer(0,IID_PPV_ARGS(&texture)))||FAILED(device->CreateRenderTargetView(texture.Get(),nullptr,&target)))return 3;
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now(),last=start;std::vector<double> samples;
    while(Clock::now()-start<std::chrono::seconds(18)){
        MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(!IsWindow(window))return 4;
        FLOAT rgb[]={.015f,.046f,.08f,1};context->ClearRenderTargetView(target.Get(),rgb);
        auto now=Clock::now();
        if(now-start>std::chrono::seconds(4))samples.push_back(std::chrono::duration<double,std::milli>(now-last).count());
        last=now;if(FAILED(swap->Present(1,0)))return 5;
    }
    double mean=std::accumulate(samples.begin(),samples.end(),0.)/samples.size();
    std::sort(samples.begin(),samples.end());
    std::cout<<"N="<<samples.size()<<" FPS="<<1000/mean<<" mean_ms="<<mean<<" p99_ms="<<samples[samples.size()*99/100]<<"\n";
    return 0;
}

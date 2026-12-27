#pragma once
#include <atomic>
#include <cstdio>
#include <cstdint>
static std::atomic<uint64_t> stage96_swaps{0};
// Counts observed fresh swap serials at successful texture uploads; not physical monitor FPS.
struct Stage96FPS {
    uint64_t start=0,last=0,base=0,presents=0,fresh=0;
    double fps=0,host=0,swap=0;
    bool ready=false;
    void presented(uint64_t serial,bool uploaded) {
        const uint64_t now=SDL_GetPerformanceCounter();
        if(!start){start=now; base=serial; last=serial;return;}
        ++presents;
        if(uploaded && serial!=0 && serial!=last){++fresh;last=serial;}
        const double elapsed=double(now-start)/double(SDL_GetPerformanceFrequency());
        if(elapsed<1.0)return;
        fps=fresh/elapsed;host=presents/elapsed;swap=(serial-base)/elapsed;ready=true;
        std::printf("[Stage96 FPS] new_upload_present_hz=%.2f present_calls_hz=%.2f guest_swap_hz=%.2f interval_ms=%.1f\n",fps,host,swap,elapsed*1000.0);
        start=now;base=serial;presents=0;fresh=0;
    }
    void draw(SDL_Renderer* r) const {
        // 3x5 pixel glyphs; a small host-only top-left overlay, not guest framebuffer.
        static constexpr unsigned glyph[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
        // F,P,S, colon, dash, decimal point, blank
        auto bits=[&](char c)->unsigned{if(c>='0'&&c<='9')return glyph[c-'0'];switch(c){case 'F':return 0x79e4;case 'P':return 0x7be4;case 'S':return 0x79cf;case ':':return 0x0410;case '-':return 0x01c0;case '.':return 0x0002;default:return 0;}};
        char label[32];if(ready)std::snprintf(label,sizeof label,"FPS: %.1f",fps);else std::snprintf(label,sizeof label,"FPS: --");
        Uint8 rr,gg,bb,aa; if(SDL_GetRenderDrawColor(r,&rr,&gg,&bb,&aa)!=0)return;
        SDL_Rect bg{8,8,128,23};SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderFillRect(r,&bg);
        SDL_SetRenderDrawColor(r,255,255,255,255);
        for(int i=0;label[i];++i){unsigned b=bits(label[i]);for(int y=0;y<5;++y)for(int x=0;x<3;++x)if(b&(1u<<(14-y*3-x))){SDL_Rect px{13+i*12+x*3,12+y*3,3,3};SDL_RenderFillRect(r,&px);}}
        SDL_SetRenderDrawColor(r,rr,gg,bb,aa);
    }
};

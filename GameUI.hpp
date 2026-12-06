#pragma once
#include "raylib.h"
#include <cstring>
#include <string>
#include <cstdlib>
#include <cmath>
inline Font readableFont{};
inline bool readableFontLoaded=false;
inline void LoadReadableFont() {
    const char* windows=std::getenv("WINDIR");
    std::string path=std::string(windows ? windows : "C:/Windows")+"/Fonts/segoeui.ttf";
    if(!FileExists(path.c_str())) path=std::string(windows ? windows : "C:/Windows")+"/Fonts/arial.ttf";
    readableFont=LoadFontEx(path.c_str(),48,nullptr,0);
    readableFontLoaded=readableFont.texture.id && readableFont.texture.id!=GetFontDefault().texture.id;
    if(readableFontLoaded) SetTextureFilter(readableFont.texture,TEXTURE_FILTER_BILINEAR);
}
inline void UnloadReadableFont() {
    if(readableFontLoaded) UnloadFont(readableFont);
    readableFontLoaded=false; readableFont={};
}
inline void ReadableText(const char* text,int x,int y,int size,Color color) {
    DrawTextEx(readableFontLoaded ? readableFont : GetFontDefault(),text,{(float)x,(float)y},(float)size,0.5f,color);
}
inline int ReadableMeasure(const char* text,int size) {
    return (int)std::ceil(MeasureTextEx(readableFontLoaded ? readableFont : GetFontDefault(),text,(float)size,0.5f).x);
}

// Fixed scratch buffer: wrapping does not allocate during rendering.
inline void UIPanel(Rectangle r) {
    DrawRectangleRounded(r,0.04f,6,{12,20,30,242});
    DrawRectangleRoundedLinesEx(r,0.04f,6,1,{62,83,99,255});
}
inline void UIWrap(const char* text,float x,float y,float width,int size,int maxLines,Color color) {
    char line[512]; int used=0, lines=0; const char* p=text;
    while (*p && lines<maxLines) {
        const char* start=p; int lastSpace=-1; used=0;
        while (*p && *p!='\n' && used<510) {
            line[used++]=*p++; line[used]=0;
            if (line[used-1]==' ') lastSpace=used-1;
            if (ReadableMeasure(line,size)>width) {
                if (lastSpace>0) { used=lastSpace; p=start+lastSpace+1; }
                else if (used>1) { --used; --p; }
                break;
            }
        }
        line[used]=0; ReadableText(line,(int)x,(int)y+lines*(size+5),size,color); ++lines;
        if (*p=='\n') ++p;
        while (*p==' ') ++p;
    }
}

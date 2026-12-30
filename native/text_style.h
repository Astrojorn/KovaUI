#ifndef KUI_TEXT_STYLE_H
#define KUI_TEXT_STYLE_H
// Shared style conversion/application for renderer and independent UIA layout.
// Input UTF-8 is validated by the caller via MultiByteToWideChar.
static int style_units(const uint8_t *text,size_t len,const uint8_t *style,size_t style_len,uint8_t *out,int units){
    if(!style_len){if(units>0)memset(out,0,(size_t)units);return 1;}
    if(!text||!style||style_len!=len||len>4096||units<0||units>4096)return 0;
    size_t b=0;int u=0;
    while(b<len){
        unsigned c=text[b];size_t step=c<0x80?1:c<0xe0?2:c<0xf0?3:4;
        int count=step==4?2:1;
        if(step>len-b||u+count>units||style[b]<'0'||style[b]>'7')return 0;
        for(size_t j=1;j<step;j++)if(style[b+j]!=style[b])return 0;
        for(int j=0;j<count;j++)out[u+j]=(uint8_t)(style[b]-'0');
        b+=step;u+=count;
    }
    return u==units;
}
static HRESULT apply_text_styles(IDWriteTextLayout *layout,const uint8_t *style,int units){
    if(!style)return S_OK;
    for(int a=0;a<units;){
        uint8_t flags=style[a];int b=a+1;while(b<units&&style[b]==flags)b++;
        DWRITE_TEXT_RANGE range={(UINT32)a,(UINT32)(b-a)};HRESULT hr=S_OK;
        if(flags&1)hr=IDWriteTextLayout_SetFontWeight(layout,DWRITE_FONT_WEIGHT_BOLD,range);
        if(SUCCEEDED(hr)&&(flags&2))hr=IDWriteTextLayout_SetFontStyle(layout,DWRITE_FONT_STYLE_ITALIC,range);
        if(SUCCEEDED(hr)&&(flags&4))hr=IDWriteTextLayout_SetUnderline(layout,TRUE,range);
        if(FAILED(hr))return hr;
        a=b;
    }
    return S_OK;
}
#endif

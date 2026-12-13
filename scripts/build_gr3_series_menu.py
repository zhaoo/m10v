"""Rebuild only the effect sheets and canister directory of the approved R9 menu."""
from pathlib import Path
from hashlib import sha256
from struct import pack, pack_into, unpack_from
import json
from PIL import Image, ImageDraw
from build_gr3_menu_hub_art import sheet
from build_gr3_roll_menu_art import INK, VALUE, GOLD, EDGE, BACKGROUND

# Two indexed backgrounds and sixteen tightly bounded value tiles. Only
# previously empty records are used. IDs match the R11 controller.
def age_art(records,fonts):
    fields=[('过期年限',['5 年','10 年','20 年']),('色偏',['自动','暖黄','青绿','品红','中性']),
            ('褪色',['无','弱','中','强']),('灰雾',['无','弱','中','强'])]
    for enabled,idx in ((True,15),(False,49)):
        image=sheet('过期胶卷',fonts)
        d=ImageDraw.Draw(image)
        def label(x,y,text,ink=INK,font='effect_label',anchor='lm'):
            d.text((x,y),text,font=fonts[font],fill=ink,anchor=anchor)
        label(668,40,'已开启' if enabled else '已关闭',GOLD if enabled else VALUE,'option','rm')
        for row,title in enumerate(['启用效果']+[v[0] for v in fields]+['恢复默认']):
            y=86+53*row+26
            d.line((34,y+26,685,y+26),fill=EDGE)
            label(51,y,title)
            if row in (1,2,3,4):
                for x,dx in ((534,6),(664,-6)):
                    d.line(((x+dx,y-6),(x,y),(x+dx,y+6)),fill=VALUE,width=2)
        label(594,112,'开' if enabled else '关',VALUE,'value','rm')
        d.rounded_rectangle((610,99,662,125),radius=13,fill=GOLD if enabled else '#727779')
        x=649 if enabled else 623
        d.ellipse((x-10,102,x+10,122),fill=BACKGROUND)
        d.line(((658,371),(664,377),(658,383)),fill=VALUE,width=2)
        label(51,438,'作用于内置扩展胶卷' if enabled else '已停用 · 保留参数',GOLD,'option')
        label(668,438,'左右调整    MENU 返回',VALUE,'option','rm')
        pal=image.convert('RGB').quantize(colors=256,dither=Image.Dither.NONE)
        table=bytes(pal.getpalette()).ljust(768,bytes(1))
        pixels=pal.tobytes()+b''.join(table[k:k+3]+bytes([255]) for k in range(0,768,3))
        assert not records[idx][2]
        records[idx]=FRAME,hash_words(pixels),pixels
    ids=iter([*range(50,64),69,70])
    for row,(_,values) in enumerate(fields,1):
        for value in values:
            idx=next(ids)
            y=86+53*row+26
            tile=Image.new('RGBA',(104,36),BACKGROUND)
            draw=ImageDraw.Draw(tile)
            draw.text((52,18),value,font=fonts['value'],fill=VALUE,anchor='mm')
            pixels=tile.tobytes()
            assert not records.get(idx,(0,0,None))[2]
            records[idx]=(547,y-18,651,y+18),hash_words(pixels),pixels

from build_gr3_roll_menu_art import (effects, catalog_canisters, canister, pack_canister,
    CANISTER_SIZE, FRAME, hash_words, MAX_PATCH_BYTES, fonts_for, font_path, donor_record)

WEB = Path(__file__).resolve().parents[1]/'web/gr3'


def build():
    donor = (WEB/'MENU-R9.M10').read_bytes()
    if sha256(donor).hexdigest() != 'a5816de8e02ab154b6513ee61325b5ce48a0b61a38d332d27f588fc6869d69c7':
        raise ValueError('Unexpected R9 donor')
    fonts = fonts_for(font_path(), Path('/System/Library/Fonts/Menlo.ttc'))
    records = {i: donor_record(donor,i) for i in range(512) if not 64<=i<256}
    for layout in range(4,8):
        for i,box,image in effects(layout,fonts,series=True):
            pixels = image.crop(box).convert('RGBA').tobytes()
            if box!=FRAME and len(pixels)>MAX_PATCH_BYTES:
                raise ValueError('Oversized menu patch')
            records[i] = box,hash_words(pixels),pixels
    # Preserve released canister pixels, reordering by ID (including stock/LUT).
    previous = {}
    for i in range(512,578):
        offset,checksum,x,y,w,h = unpack_from('<IIHHHH',donor,16+i*16)
        pixels = donor[offset:offset+w*h+1024]
        previous[unpack_from('<I',pixels)[0]] = ((x,y,x+w,y+h),checksum,pixels)
    for i,(film,_,identity) in enumerate(catalog_canisters(series=True),512):
        if 335<=film<=344:
            pixels = pack_canister(canister(identity,fonts),film)
            records[i] = (0,0,*CANISTER_SIZE),hash_words(pixels),pixels
        else:
            records[i] = previous[film]
    age_art(records,fonts)
    count = 588
    shared={}
    data = bytearray(16+count*16)
    for i,(box,checksum,pixels) in sorted(records.items()):
        if not pixels:
            continue
        x,y,r,b = box
        pixels=bytes(pixels)
        if pixels not in shared:
            shared[pixels]=len(data)
            data.extend(pixels)
        pack_into('<IIHHHH',data,16+i*16,shared[pixels],checksum,x,y,r-x,b-y)
    if len(data)>=32*1024*1024:
        raise ValueError('Menu exceeds camera file limit')
    pack_into('<4sIII',data,0,b'MN11',11,count,len(data))
    return data


if __name__=='__main__':
    data = build()
    (WEB/'MENU-R11.M10').write_bytes(data)
    meta = dict(format='MN11',bytes=len(data),sha256=sha256(data).hexdigest(),
                record_count=588,effect_row_height=40,expiry=['关','5 年','10 年','20 年'])
    (WEB/'MENU-R11.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2)+'\n')

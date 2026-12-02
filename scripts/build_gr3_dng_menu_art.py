"""Add DNG滤镜 to MNU8 without replacing existing artwork or native geometry."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from struct import pack,pack_into,unpack_from
from PIL import Image,ImageDraw
from build_gr3_menu_hub_art import BACKGROUND,INK,VALUE,font_path,pingfang,list_row
from pack_gr3_menu_hub import hash_words,MAX_PATCH_BYTES

DONOR_SHA256='d560bde9921bccb065018e24182782c001956851fbb4264392e570671b61b2d0'
COUNT=578
HEADER=16+COUNT*16

def build(donor):
    if sha256(donor).hexdigest()!=DONOR_SHA256:
        raise ValueError('DNG artwork requires the exact reviewed MNU8 donor')
    if unpack_from('<4sIII',donor)!=(b'MNU8',8,COUNT,len(donor)):
        raise ValueError('Wrong MNU8 header')
    records={}
    for index in range(COUNT):
        offset,checksum,x,y,w,h=unpack_from('<IIHHHH',donor,16+index*16)
        length=(1024+w*h if index>=512 else w*h*4) if w*h else 0
        records[index]=((x,y,w,h),checksum,donor[offset:offset+length])
    for index in range(507,512):
        if records[index][2]:raise ValueError(f'DNG patch {index} is already used')
    fonts=pingfang(font_path())
    def frame(index):
        box,_,pixels=records[index]
        if box!=(0,0,720,480):raise ValueError('Expected native full frame')
        return Image.frombytes('RGBA',(720,480),pixels).convert('RGB')
    def save(index,image,box):
        x,y,right,bottom=box
        raw=image.crop(box).convert('RGBA').tobytes()
        if box!=(0,0,720,480) and len(raw)>MAX_PATCH_BYTES:
            raise ValueError('DNG patch exceeds native scratch capacity')
        records[index]=((x,y,right-x,bottom-y),hash_words(raw),raw)
    for layout,row in ((8,5),(9,6)):
        image=frame(layout)
        list_row(ImageDraw.Draw(image),row,'DNG滤镜','关',fonts)
        save(layout,image,(0,0,720,480))
        selected=image.copy()
        ImageDraw.Draw(selected).rectangle((570,86+row*53,650,86+(row+1)*53-2),fill=BACKGROUND)
        ImageDraw.Draw(selected).text((644,112+row*53),'开',font=fonts['value'],fill=VALUE,anchor='rm')
        save(509+layout-8,selected,(570,86+row*53,650,86+(row+1)*53-1))
    picker=frame(13)
    draw=ImageDraw.Draw(picker)
    draw.rectangle((90,18,349,60),fill=BACKGROUND)
    draw.text((90,40),'DNG滤镜',font=fonts['title'],fill=INK,anchor='lm')
    save(507,picker,(90,18,350,61))
    for index,y,text in ((508,245,'关闭：DNG 保留原厂白平衡与预览。'),
                         (511,275,'JPEG 与取景继续使用滤镜。')):
        draw.text((51,y+1),text,font=fonts['summary'],fill=VALUE)
        save(index,picker,(50,y,650,y+18))
    directory=bytearray(COUNT*16);payload=bytearray()
    for index,(box,checksum,raw) in records.items():
        if not raw:continue
        pack_into('<IIHHHH',directory,index*16,HEADER+len(payload),checksum,*box)
        payload.extend(raw)
    size=HEADER+len(payload)
    if size>=32*1024*1024:raise ValueError('DNG menu exceeds native file limit')
    resource=pack('<4sIII',b'MNU9',9,COUNT,size)+directory+payload
    return resource,{'format':'MNU9','record_count':COUNT,'bytes':size,
        'sha256':sha256(resource).hexdigest(),'donor_sha256':DONOR_SHA256,
        'dng_filter':{'label':'DNG滤镜','default':False,'overview_rows':{'8':5,'9':6},
                      'overview_on_patches':[509,510],'picker_frames':[13,14],
                      'picker_patches':[507,508,511]}}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('donor',type=Path);p.add_argument('output',type=Path)
    args=p.parse_args();resource,manifest=build(args.donor.read_bytes())
    args.output.write_bytes(resource)
    args.output.with_suffix('.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n')
    print(json.dumps(manifest,ensure_ascii=False))

if __name__=='__main__':main()

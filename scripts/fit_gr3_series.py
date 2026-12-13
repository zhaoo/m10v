"""Author ten display-referred targets and fit the GR III native ISP offline.

Run with python -m scripts.fit_gr3_series. The error measures only reconstruction
of these artistic targets, never fidelity to film, a camera or a movie.
"""
import json
from pathlib import Path

from scripts.fit_gr3_leica_native import BASE, native_header, digest
from scripts.verify_gr3_anime_e6_reference import verify_profile

ROOT = Path(__file__).resolve().parents[1]
REPORT = 'native/gr3/series-reference.json'
HEADER = 'native/gr3/m10v_series_profiles.h'
PREVIEW = 'web/gr3/series-luts.json'
# ID, directory label, brand, pack title, code, color, UI description,
# shadow / mid / white output at 0, .5, 1 (8 bit), chroma, S curve.
STYLES = [
 (335,'Kodachrome 64','KODAK','K64','64','#ac3525','浓郁红蓝，深黑位与暖白。',(4,3,4),(136,128,119),(255,252,244),1.09,.31),
 (336,'Fuji Nostalgic','FUJI','NOSTALGIC','NEG','#99572d','琥珀高光，深暖中间调与青色暗部。',(13,18,23),(147,126,108),(255,242,211),.91,.21),
 (337,'Fuji REALA ACE','FUJI','REALA','ACE','#256350','中性肤色，克制的色彩与清晰层次。',(5,6,7),(129,131,132),(251,251,249),.96,.16),
 (338,'Japan Air','M10V','AIR','JP','#41848b','Airy mint greens and soft shadows.',(27,38,44),(162,173,171),(255,255,249),.74,-.13),
 (339,'Wong KarWai','M10V','WKW','HK','#194635','Teal shadows, warm tungsten light and deep reds.',(2,12,14),(113,126,87),(255,227,164),1.08,.37),
 (340,'Y2K','M10V','Y2K','2000','#654ba4','千禧数码，冷白高光、蓝紫阴影与硬反差。',(7,4,18),(135,133,154),(248,253,255),1.12,.43),
 (341,'Fuji ETERNA','FUJI','ETERNA','CINE','#495568','柔和低饱和电影色，暗部保留层次。',(16,21,24),(124,125,120),(235,232,223),.69,-.08),
 (342,'Ilford HP5','ILFORD','HP5','400','#373a37','中反差纪实黑白，保留中灰过渡。颗粒可另调。',(6,6,6),(132,132,132),(248,248,248),0,.24),
 (343,'Dubblefilm Bubblegum','DUBBLE','BUBBLEGUM','200','#bb3978','亮部浅粉，暗部洋红。',(54,5,42),(179,115,155),(255,226,241),.85,.14),
 (344,'Dubblefilm Apollo','DUBBLE','APOLLO','200','#265092','深蓝阴影、黄色高光与明亮红色。',(3,11,57),(149,130,121),(255,242,176),1.04,.24),
]


def target(style, rgb):
    film = style[0]
    black, mid, white, saturation, contrast = style[-5:]
    y = rgb @ [.285,.605,.110] if film == 342 else rgb @ [.25,.65,.10]
    luma = y[:,None]
    stops = np.array([black,mid,white])/255
    # Smooth quadratic neutral axis plus contrast pivoting around mid gray.
    axis = (1-luma)*stops[0]+luma*stops[2]
    axis += 4*luma*(1-luma)*(stops[1]-(stops[0]+stops[2])/2)
    axis += contrast*2*luma*(1-luma)*(luma-.5)
    out = axis + saturation*(rgb-luma)
    red,green,blue = rgb.T
    if film in (335,339,344):
        out += np.maximum(red-np.maximum(green,blue),0)[:,None]*[.10,-.05,-.035]
    if film == 335:
        out += np.maximum(blue-red,0)[:,None]*[-.03,0,.08]
    if film in (338,339):
        out += np.maximum(green-red,0)[:,None]*[-.05,0,.15]
    return np.clip(out,0,1)


def packed(report):
    return (native_header(report).replace('leica-reference','series-reference')
            .replace('native_leica_', 'native_series_').replace('_frame[4]', '_frame[10]')
            .replace('_hue[4]', '_hue[10]'))


def verify(root=ROOT):
    report = json.loads((root/REPORT).read_text())
    stocks = json.loads((root/PREVIEW).read_text())['stocks']
    if [s['id'] for s in stocks] != list(range(335,345)) or len(report['native_profiles_full']) != 10:
        raise ValueError('Series identity mismatch')
    for spec,q in zip(stocks,report['native_profiles_full']):
        verify_profile(q)
        values = bytes(spec['native_values'])
        if len(values)!=10125 or digest(values)!=q['preview_sha256'] or q['film_id']!=spec['id']:
            raise ValueError('Series preview mismatch')
    if (root/HEADER).read_text()!=packed(report):
        raise ValueError('Series native data mismatch')


def generate():
    from scripts.fit_gr3_native_film_targets import fit, quantize, render_quantized
    from scripts.analyze_gr3_film_color_targets import metrics
    base = np.array(json.loads((ROOT/BASE).read_text())['base_gamma_q14']) / 16384
    grid = np.stack(np.meshgrid(*[np.linspace(0,1,15)]*3,indexing='ij'),axis=-1).reshape(-1,3)
    grey = np.repeat(np.linspace(0,1,257)[:,None],3,axis=1)
    train = np.vstack((np.random.default_rng(335).random((3072,3)),grey,grey,grey))
    test = np.random.default_rng(344).random((16384,3))
    report = dict(scope='quantized ISP vs authored target only',camera_validated=False,native_profiles_full=[])
    preview = dict(size=15,bits=8,order='RGB, blue fastest',stocks=[])
    for style in STYLES:
        film,name,brand,title,code,color,description = style[:7]
        params,_ = fit(train,target(style,train),base,iterations=650,constrain_native=True,monochrome=film==342)
        q = quantize(params)
        verify_profile(q)
        values = np.rint(render_quantized(q,grid,base)*255).astype('uint8')
        q.update(film_id=film,preview_sha256=digest(values.tobytes()),
                 holdout=metrics(target(style,test),render_quantized(q,test,base)))
        report['native_profiles_full'].append(q)
        preview['stocks'].append(dict(id=film,name=name,key=name.lower().replace(' ','-'),
            brand=brand,title=title,code=code,color=color,description=description,
            approximation=True,camera_calibrated=False,official_lut=False,native_values=values.ravel().tolist()))
        print(name,q['holdout']['de00_p95'],flush=True)
    for file,data in [(REPORT,report),(PREVIEW,preview)]:
        (ROOT/file).write_text(json.dumps(data,ensure_ascii=False,separators=(',',':'))+'\n')
    (ROOT/HEADER).write_text(packed(report))
    verify()


if __name__=='__main__':
    import numpy as np
    generate()

"""Build R21/R22/R23 camera diagnostics; retain the R20 service log ABI."""
import argparse, json, os, struct, subprocess, tempfile, zipfile
from pathlib import Path
from package_gremote_connection import ROOT, _audit_elf, _candidate, _film_pack, build_service, need, sha
from package_gr3_roll_log import LOG_START, android_apk, diagnostic_startup

APK_SHA256 = '77965cf4fab8a79699d0a1df35d3f2da087db5e505a8f4ec34ddff2478c5b6fd'
R28_APK_SHA256 = '021e1aa91ddaef70506e08cd9a947a7a13ae331330835b6b3c04543b305fa6a9'
R29_APK_SHA256 = '366ef46d5c0175ce4b90366767ac988fe770571eb6d90d50dc9e8f38093c3947'
R29_GUIDE = ROOT/'docs/testing/2026-12-13-gr3-r29-1.md'
R28_GUIDE = ROOT/'docs/testing/2026-12-12-gr3-r28.md'
R20_START = LOG_START.replace(b'R16', b'R20').replace(b'r16', b'r20')
R20_TTL = diagnostic_startup().replace(b'R16', b'R20').replace(b'r16', b'r20')
INSTRUCTIONS = '''M10V GR III 2.10 R21 光标切卷 / 裁切蒙版修复测试包（2026-12-01）
基于 main 14b0d9b 的既有工作树，在 develop 上修复。ADJ 光标移动立即选择滤镜，Fn 调整该款参数，不必先按 OK。原厂 Custom1/2 保持原生选择；拍摄中胶卷锁定规则继续保留。
修正关闭原厂网格时裁切蒙版在重复刷新中被隐藏再显示的问题。显式隐藏、ADJ 背景、视频和强制画幅仍由原路径处理。仅适用 GR III 官方 2.10 基线；实机 LCD、兼容性和性能尚待本候选验证。
为兼容现有日志解码器，服务仍使用 R20*.TXT / R20_REVIEW / R20_STAGE / R20_BANK 文件名和标记。以本包 manifest 的固件 SHA、identity 和 build_id 确认候选，不能仅凭 R20 文件名识别版本。
Live 仍显示“暂不可用”，采集、缓存与传输关闭。本包仅显式打开原生日志和 SD 服务诊断。

安装
先关机并备份 SD 卡、原固件、SCRIPT/STARTUP.TTL、M10V 目录及自定义 LUT，不删除照片或个人配方。
1. 按原已确认升级流程使用 01_FIRMWARE/SD_ROOT/fwdc239b.bin，完成后关机并移走卡根目录升级 BIN。
2. 合并 02_SERVICE/SD_ROOT/SCRIPT 内容到卡中；已有其他插件时合并 STARTUP.TTL 启动命令，保留原启动顺序，不覆盖整个 SCRIPT。
3. 匹配胶卷与菜单资源分别在 03_FILMS 和 04_MENU，将对应 SD_ROOT/M10V 下单个文件放到卡中。保留自定义 LUT 和机身配置。
4. Android 可使用随包 05_ANDROID/GRemote.apk（正式 1.2.15）；离线复现优先不连接手机。
相机须已启用 SD 脚本，服务每次开机只启动一次，不在同次开机热重启。本包不自动写卡或刷机。

本次检查
1. 记录当前胶卷模式（拍摄中 / 已暂停 / 未开卷）。保留已有胶卷和设置，不新建或删除胶卷。
2. 在 ADJ 影像控制中移动光标，确认无需 OK 就切换当前滤镜；立即按 Fn，确认详情名称，分别修改两款胶卷的不同参数，再进入确认互不串改。原厂 ADJ 与扩展第 6–9 格均检查一次；顺带检查原厂风格和 Custom1/2。
3. 暂停或收卷后切换 3:2 → XPan → 6x7 → 3:2（启用 Half 时再检查 Half 和 16:9），每次返回取景等待 15 秒，先不半按，观察蒙版。再半按/松开、切 DISP、单拍、回放返回，检查不闪烁且无蒙版残留。仍闪烁时请记录视频及当时比例、网格设置、进入方式。
4. 保留现有配方、RAW+JPEG、边框/HDF/水印设置，检查一次 Fn 返回、首张和连续三张、回放、重启后的设置。关机后尽快复制日志，避免反复开机覆盖尾窗。既有边框黑屏诊断保留，但本次没有宣称修复该独立问题。

回传文件
SD 卡根目录所有 M10VMN*.BIN、M10VCP*.BIN、M10VIO*.BIN、M10VAK*.BIN；如存在 M10VTO*.BIN 也一起保留。
M10V 目录中的 R20BOOT.TXT、R20WORK.TXT、R20FAULT.TXT、R20RAM.TXT、R20TTL.TXT：存在的全部回传；没有生成的请说明“未生成”，不要创建空文件。
同时保留本包 manifest.json / 构建来源.json，以及上述测试 JPG 或设置照片。日志不存在不能单独证明代码没有执行。
本包包含 360-383 胶卷选择与 Fn 交接日志，新增 382 记录光标行、实际当前 tone 与 Custom bank；400-417 记录画幅请求、属性读回、Half 开关和入口。另由 Linux 服务将 JPEG 等待前后计数与 QuickView 状态写入 R20WORK.TXT 的 R20_REVIEW 行；拍摄回调不写 SD；R20_STAGE / R20_BANK 保留真实回显和几何通知的标量记录。蒙版绘制回调不新增 SD 写入或每帧日志。

恢复
关机后恢复备份的 STARTUP.TTL 和原固件，仅撤除本包 MCW1101 服务，保留其他插件、设置和照片。
'''


def require_current_sources(receipt):
    command = """
import {createHash} from 'node:crypto';
import {nativeSourceFingerprint} from './node/gr3-m10v-native-build.mjs';
import {companionSourceFingerprint} from './node/gr3-companion-owner.mjs';
import {integrationFingerprint} from './node/gr3-integrated-components.mjs';
const runtime=createHash('sha256').update(nativeSourceFingerprint()+companionSourceFingerprint()).digest('hex');
process.stdout.write(JSON.stringify({runtime_source_sha256:runtime,integration_source_sha256:integrationFingerprint()}));
"""
    current = json.loads(subprocess.check_output(
        [os.environ.get('M10V_NODE','node'),'--input-type=module','-e',command],cwd=ROOT))
    need(all(receipt.get(key) == value for key, value in current.items()),
         'R21 candidate is stale: native or crop integration sources differ; rebuild before packaging')
    return current

def reviewable_source_patch(native):
    result=subprocess.check_output(['git','diff','--binary','HEAD'],cwd=ROOT)
    pending=subprocess.check_output(['git','ls-files','--others','--exclude-standard','-z'],cwd=ROOT).decode().split('\0')
    wanted=set(native.get('sources',{}))|{'tests/test_gr3_five_controls_arm.py','tests/test_gr3_film_adjustments.py',
        'node/gr3-film-wb.test.mjs',
        'tests/test_gr3_adjustment_responsiveness_arm.py',
        'tests/test_gr3_wb_return_consumer_arm.py',
        'docs/testing/2026-12-02-gr3-controls-wb-r24.md',
        'tests/test_gr3_per_film_wb.py','tests/test_gr3_per_film_wb_arm.py',
        'docs/testing/2026-12-01-gr3-per-film-wb-r23.md',
        'docs/superpowers/specs/2026-12-01-gr3-per-film-wb-design.md',
        'docs/superpowers/plans/2026-12-01-gr3-per-film-wb.md',
        'docs/testing/2026-12-01-gr3-five-controls-r22.md',
        'docs/superpowers/specs/2026-12-01-gr3-five-native-adjustments-design.md',
        'docs/superpowers/plans/2026-12-01-gr3-five-native-adjustments.md',
        'docs/testing/2026-12-10-gr3-crop-r26.md'}
    if native.get('companion',{}).get('extensions',{}).get('features',{}).get('r28'):
        wanted.update({'contracts/extensions-r28.json','tests/test_gr3_assist_r28_arm.py',
                       'docs/testing/2026-12-12-gr3-r28.md','docs/testing/2026-12-10-gr3-crop-r27.md'})
    wanted.update(n for n in pending if n.startswith('tests/test_gr3_dng_') or n=='node/gr3-dng-filter.test.mjs' or n in ('scripts/gr3_immutable_overlap.py','tests/test_gr3_immutable_overlap.py','tests/test_gr3_roll_dng_canonical_arm.py','docs/testing/2026-12-02-gr3-dng-filter-r25.md'))
    wanted.update(n for n in pending if n.startswith(('web/gr3/film-icons/', 'web/gr3/MENU-R10.','web/gr3/MENU-R11.','native/gr3/m10v_age_isp.inc','docs/testing/2026-12-13-gr3-r30', 'scripts/build_gr3_series_menu', 'tests/test_gr3_series', 'node/gr3-series', 'docs/testing/2026-12-12-gr3-r29','docs/testing/2026-12-13-gr3-r29-1')))
    for name in sorted(set(pending)&wanted):
        diff=subprocess.run(['git','diff','--no-index','--binary','--','/dev/null',name],cwd=ROOT,capture_output=True)
        need(diff.returncode==1 and diff.stdout.startswith(b'diff --git '),'cannot capture new source: '+name)
        result+=diff.stdout
    return result


def package(candidate, apk, output, iteration=None):
    candidate, apk, output = Path(candidate), Path(apk), Path(output)
    need(not output.exists(), 'output already exists')
    receipt, firmware, native, identity = _candidate(candidate)
    five_controls=bool(native.get('film_adjustments'))
    white_balance=native.get('per_film_white_balance')
    need(iteration in (None,'R24','R25','R26','R28','R29','R30') and (iteration!='R24' or white_balance), 'unsupported diagnostic iteration')
    if white_balance:
        need(five_controls and white_balance.get('schema')=='m10v-gr3-per-film-wb/v1' and
             white_balance.get('range')==[-14,14] and white_balance.get('final_axes')is True and
             white_balance.get('unset_inherits_body')is True and white_balance.get('body_bank_writes')==0 and
             white_balance.get('capture_before_native_gain')is True and
             white_balance.get('live_before_native_gain')is True and white_balance.get('live_history_axes')is True,
             'R23 WB identity or native capture contract differs')
    need(native.get('roll_capture') and native.get('menu_hub'), 'R20 requires the native roll/menu bundle')
    need(native.get('debug_mode') is True and native.get('debug_log') and native['companion'].get('debug_mode') is True,
         'R20 requires explicit native and companion-owner debug mode')
    need(native.get('debug_scope') == 'controls' and native['debug_log'].get('adj_exit_trace') is True,
         'R20 requires focused controls diagnostics')
    need(native['companion']['extensions']['features'].get('live', False) is False,
         'R20 controls diagnostics must keep Live disabled')
    need(not any(name.startswith(('m10v_live_device_', 'm10v_live_camera_')) for name in native['symbols']),
         'Live producer or allocator remains linked')
    need(native['roll_capture'].get('review_diagnostic') == 'scalar-pre/post-JPEG-wait-v1',
         'R20 requires the read-only JPEG/review diagnostic suffix')
    need(native['roll_capture'].get('review_handoffs') == 'native-publication-playback-display-v2',
         'R20 requires real review publication/Playback/display checkpoints')
    series = iteration in ('R29','R30')
    guide = ROOT/'docs/testing/2026-12-13-gr3-r30.md' if iteration=='R30' else R29_GUIDE if series else R28_GUIDE
    r28 = iteration in ('R28','R29','R30')
    need(r28 == bool(native['companion']['extensions']['features'].get('r28')), 'R28 feature/iteration mismatch')
    if r28:
        need(white_balance and 'm10v_r28_dim_drive' in native['symbols'] and
             native['companion']['extensions']['available']==0xffffffff and
             native['dng_filter']['capture']['second_pass_metadata_bytes']==160, 'incomplete R28 firmware')
    need(sha(apk.read_bytes()) == ('99f4522e0759b751d10cb4478c0033235a5c50eded22abe9eb8837097837ea8a' if iteration=='R30' else R29_APK_SHA256 if series else R28_APK_SHA256 if r28 else APK_SHA256), 'wrong signed GRemote APK for this iteration')
    need('m10v_settings_controller_shutdown_config' in native['symbols'] and
         receipt.get('power_images',{}).get('shutdown_album_menu',{}).get('entries') == 3,
         'R21 requires the current three-image shutdown album and its existing menu row')
    sources = require_current_sources(receipt)
    revision = subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT).decode().strip()
    source_patch = reviewable_source_patch(native)
    menu_version=11 if iteration=='R30' else 10 if series else 9 if iteration in ('R25','R26','R28','R29','R30') else 8
    menu = (ROOT/f'web/gr3/MENU-R{menu_version}.M10').read_bytes()
    menu_meta = json.loads((ROOT/f'web/gr3/MENU-R{menu_version}.json').read_text())
    need(sha(menu) == menu_meta['sha256'] and struct.unpack_from('<4sIII', menu) ==
         (b'MN11' if iteration=='R30' else b'MN10' if series else ('MNU'+str(menu_version)).encode(), menu_version, menu_meta['record_count'], len(menu)), 'menu archive differs')
    with tempfile.TemporaryDirectory(prefix='gr3-controls-r20-') as temporary:
        work = Path(temporary)
        service = build_service(work/'service', candidate_dir=candidate, hotspot_pairing=True,
            catalog_hash=identity['catalogHash'], renderer_hash=identity['rendererHash'], diagnostics=True)
        elf = (work/'service/m10v-companion.elf').read_bytes()
        _audit_elf(elf)
        need(service['firmwareSha256'] == sha(firmware) and service['serviceSha256'] == sha(elf), 'firmware/service identity differs')
        need(service['diagnosticsEnabled'] is True and service['liveEnabled'] is False and
             all(marker in elf for marker in (b'R20_ELF_ENTRY', b'R20WORK.TXT', b'R20FAULT.TXT', b'ROLL_DIAG', b'ROLL_SD', b'R20_REVIEW', b'R20_STAGE', b'R20_BANK')),
             'R20 diagnostics are not linked or Live is enabled')
        need(not (work/'service/pairing.json').exists(), 'retained pairing credentials are prohibited')
        need(service['reachableStackBoundBytes'] <= 4096 and service['stagingStaticBytes'] + 4096 <= 65536,
             'service memory budget exceeded')
        films, film_audit = _film_pack(work, identity)
        apk_bytes = android_apk(apk, identity, service)
    need(require_current_sources(receipt) == sources and
         reviewable_source_patch(native) == source_patch,
         'R21 sources changed while assembling the service; rebuild the package')
    instructions=INSTRUCTIONS
    if five_controls:
        instructions=instructions.replace('R21 光标切卷 / 裁切蒙版修复','R22 五项胶卷调参 / 光标切卷 / 裁切蒙版修复')
        instructions+='\n五项调参检查：高低调、对比度、饱和度、锐度、清晰度，各 -4 至 +4，默认 0。黑白卷不显示饱和度。分别修改两款卷后切换、重启、恢复默认并核对互不串改；检查 U 档保存与切换。原厂滤镜继续使用原有参数。清晰度与 HDF/模糊共用空间模块，已开启的 HDF/模糊保持原有优先级，关闭后使用胶卷清晰度。日志 detail.change 的参数 30–34 为上述五项，解码值已转换为 -4 至 +4。\n'
    if white_balance:
        instructions=instructions.replace('R22 五项胶卷调参 / 光标切卷 / 裁切蒙版修复','R23 逐卷白平衡 / 五项调参 / 光标切卷 / 裁切蒙版修复')
        instructions+='''
逐卷白平衡检查
1. 入口：ADJ 光标选卷 → Fn 胶卷详情 → 白平衡偏移。使用原厂二维色盘，方向键调整，按原厂确认键保存、返回键取消，两轴各 ±14。
2. 每卷保存最终 A/B、G/M 值，与机身偏移不相加。未设置的卷跟随机身；明确保存中心0/0后覆盖机身偏移。AWB、日光、手动色温等基础白平衡模式仍由机身管理。
3. 先记下原参数。给两款卷设置相反偏移并确认，来回切卷、重启、保存/切换 U 档后核对独立值。修改第三款后取消，重新进入应保留原值。切回原厂滤镜，核对机身原来的偏移仍在。
4. 用固定场景比较中心值和明显偏移，检查取景、JPEG、即时回放及连续三张；再切换基础 WB 模式。首张、连拍和回放均需本候选真机反馈，离线结果不能替代。
5. 胶卷详情的恢复默认同时清除此卷白平衡、五项参数及原有质感设置，请先保存记录。清除后此卷重新跟随机身。
6. 保留 RAW+JPEG、HDF/边框/水印、胶卷模式、ADJ 原厂与扩展入口、XPan/6x7/Half 的既有回归。
新增日志420–424及426记录白平衡进入尝试、移动、保存、取消、胶卷与存档身份；保留保存失败结果。WB 日志位于 M10VCP*.BIN，根据 film.wb.* 阶段识别；取景及 WB 运算不新增逐帧 SD 写入。请回传完整原始 JPG（保留当张 WB 配方记录）、上述日志、manifest.json，并注明操作顺序与基础白平衡模式。
新版 M10VT*.BIN 使用版本2记录。回退旧包时需同时恢复升级前的配置备份，旧包不会识别新版WB记录。
06_DIAGNOSTICS 内附离线回归记录和 Python3 日志解码器，仅需标准库；可运行 python3 read_gr3_debug_log.py --help 查看用法。请同时保留原始BIN日志，解析后的文本不能替代原始文件。
'''
    if iteration in ('R24','R25','R26','R28','R29','R30'):
        instructions=instructions.replace('R23 逐卷白平衡','R24 调参响应 / 白平衡返回修复 / 逐卷白平衡').replace('2026-12-01','2026-12-02')
        instructions+='\nR24 修复检查：持续按方向键调整五项参数，检查尺标和画面连续响应。成功调参/白平衡移动不再逐步写SD诊断页，仍逐次保存并验证配置；失败及恢复默认保留诊断。白平衡确认/取消后检查返回Fn、再次进入、再返回取景，日志film.wb.return记录父路由与保留实例。请勿继续使用已复现故障的R23包。\n'
        instructions=instructions.replace('新增日志420–424及426记录白平衡进入尝试、移动、保存、取消、胶卷与存档身份','日志420、422–424、426–427记录白平衡进入尝试、保存、取消、返回、胶卷与存档身份')
        instructions=instructions.replace('日志 detail.change 的参数 30–34 为上述五项，解码值已转换为 -4 至 +4。','调参失败仍记录 film.fn.write.* 的目标与结果；成功步不逐项写SD日志。')
        instructions+='\n回传时请另外保留SD卡根目录 M10VT*.BIN 配置双页，便于核对最终参数值；不要用空文件替代缺失文件。\n'
    if iteration in ('R25','R26','R28','R29','R30'):
        dng=native.get('dng_filter',{})
        need(dng.get('label')=='DNG滤镜' and dng.get('default')is False and dng.get('pipeline_ready')is True and dng.get('capture'), 'R25 requires completed native DNG integration')
        instructions=instructions.replace('R24 调参响应 / 白平衡返回修复 / 逐卷白平衡','R25 DNG滤镜 / 调参响应 / 白平衡返回修复 / 逐卷白平衡')
        instructions+='\nDNG滤镜：M10V设置中新增全局“DNG滤镜”，默认关闭。关闭时保留机身白平衡、原厂DNG元数据和原厂内嵌预览；JPEG与相机取景继续使用所选滤镜。开启时沿用原先DNG效果。设置不随胶卷或U档切换，确认后双页保存，取消不改。\n测试顺序：先只拍JPEG，再DNG、RAW+JPEG；分别检查关/开，切卷、重启后的开关值，以及相册回放、连拍、胶卷计数。关闭并拍RAW+JPEG时，DNG原厂预览与JPEG滤镜需要原生ISP分别处理，额外耗时待真机测量；没有CPU整图调色。\n必要日志：430记录开关保存，431记录每张DNG处理阶段、机身白平衡快照、保留空间和预览结果。若预览保留失败，本张JPEG+DNG均走原厂处理，日志标记stock-fallback和负错误码，下一张恢复。没有逐帧或逐按键新增SD日志。另请回传卡根目录 DNGFLT0.BIN、DNGFLT1.BIN（存在的文件）和同张DNG/JPEG；没有照片也不影响安装测试。\n本包为待真机验证候选，未宣称真实成片、性能或兼容性已经验证。\n'
    if iteration=='R26':
        installation=INSTRUCTIONS[INSTRUCTIONS.index('安装\n'):INSTRUCTIONS.index('本次检查\n')]
        instructions='''M10V GR III 2.10 R26 裁剪／相册回放测试候选（2026-12-10）
仅适用于 GR III 2.10，基于线上 R25 / main 33f1414，在 develop 开发。
修复已在原 R25 固件离线复现的 RAW+JPEG 双遍处理输入视图复用缺陷；保留 R25 胶卷、独立调参/白平衡、DNG滤镜、菜单和其他功能，Live 仍不可用。
用户反馈“即时回放正常，之后按播放键进相册才偏移”。当前未获得原始JPG/DNG或真机对照，不能认定上述缺陷是这一现象的唯一根因，不能声称相册偏移已实机修复。
本包需要匹配固件和服务；菜单沿用 R9，GRemote 沿用 1.2.15，已有同版本 App 可继续使用。日志沿用 R20 文件名前缀，以 manifest 中的 identity、固件SHA和build_id识别本候选。

'''+installation+'''本次检查
1. 固定机位，在画面中心放十字标记、四角放不同标记。记下当前画幅、保存格式及“M10V设置 → DNG滤镜”的值。
2. 3:2、RAW+JPEG、DNG滤镜关闭，依次拍28/35/50mm。分别比较取景、即时回放、按播放键进相册、导出到手机/电脑的原始JPEG中心。测试只对新拍照片有效，不会修复卡上历史文件。
3. 再检查JPEG-only、DNG滤镜开启的RAW+JPEG，以及常用XPan/6×7；先记住旧设置，完成后可恢复。检查首张、连续三张、回放返回和重启。
4. 若仍偏移，保留同张原始JPG和DNG、焦距/画幅/DNG滤镜设置，以及M10VMN*.BIN、M10VCP*.BIN、M10VIO*.BIN和M10V目录中实际生成的R20*.TXT。缺失文件不必造空文件。只有日志、截图或即时回放均不能替代原始照片与内嵌预览对照。

修复只增加两遍原生处理之间的160字节描述信息保存/恢复；不增加整图CPU调色或像素复制。真实相册效果、拍摄耗时、连拍和兼容性待这个包实测。
06_DIAGNOSTICS包含离线结果及日志解码器；原厂R25对照用例故意失败的记录单独标为r25-crop-red.log，不代表R26测试失败。全工程历史失败与本次相关回归分开记录。

恢复
关机后恢复备份的R25固件、匹配服务及STARTUP.TTL启动段，保留其他插件、个人配置、自定义LUT和照片。请勿同时保留两段M10V启动命令，不在同次开机热重启服务。
本包未发布、未自动写卡或刷机；当前状态 WAITING_FOR_USER_VALIDATION。
'''
    if r28:
        instructions=guide.read_text()
    files = {'开始前必读.txt':instructions.encode(),
        'provenance/source.patch':source_patch,
        '01_FIRMWARE/SD_ROOT/fwdc239b.bin':firmware,
        '02_SERVICE/SD_ROOT/SCRIPT/STARTUP.TTL':R20_TTL,
        '02_SERVICE/SD_ROOT/SCRIPT/MCW1101/SERVICE.SH':R20_START,
        '02_SERVICE/SD_ROOT/SCRIPT/MCW1101/SERVICE.BIN':elf,
        '03_FILMS/SD_ROOT/M10V/FILMS.M10':films,
        '04_MENU/SD_ROOT/M10V/MENU.M10':menu,
        '05_ANDROID/GRemote.apk':apk_bytes,
        'provenance/firmware-receipt.json':json.dumps(receipt,indent=2).encode(),
        'provenance/runtime-manifest.json':json.dumps(native,indent=2).encode(),
        'provenance/service-receipt.json':json.dumps(service,indent=2).encode(),
        'provenance/film-pack-audit.json':json.dumps(film_audit,indent=2).encode()}
    if white_balance and not r28:
        files['06_DIAGNOSTICS/read_gr3_debug_log.py']=(ROOT/'scripts/read_gr3_debug_log.py').read_bytes()
        files['06_DIAGNOSTICS/测试记录.md']=(ROOT/('docs/testing/2026-12-10-gr3-crop-r26.md' if iteration=='R26' else 'docs/testing/2026-12-02-gr3-dng-filter-r25.md' if iteration=='R25' else 'docs/testing/2026-12-02-gr3-controls-wb-r24.md' if iteration=='R24' else 'docs/testing/2026-12-01-gr3-per-film-wb-r23.md')).read_bytes()
    if iteration=='R26':
        evidence=ROOT/'builds/gr3-crop-r26-20261210'
        summary=json.loads((evidence/'final-offline-verification.json').read_text())
        need(summary['firmwareSha256']==sha(firmware) and summary['criticalArmPassed']>=22 and summary['dngComponentPassed']>=58 and not summary['newFailures'], 'R26 offline evidence does not match this firmware')
        need(native['dng_filter']['capture'].get('second_pass_metadata_bytes')==160,'R26 input geometry recovery absent')
        for name in ('final-offline-verification.json','critical-arm.log','dng-components.log','node-tests.log','r25-crop-red.log','texture-preservation.json','source-freeze.json','r25-known-node-failures.json'):
            files['06_DIAGNOSTICS/离线验证/'+name]=(evidence/name).read_bytes()
    if iteration=='R25':
        evidence=ROOT/'builds/gr3-dng-filter-r25-20261202'
        summary=json.loads((evidence/'final-offline-verification.json').read_text())
        need(summary['firmwareSha256']==sha(firmware) and summary['criticalArmPassed']==22 and summary['dngComponentPassed']==58 and summary['nodePassed']==7 and not summary['newFailures'], 'R25 offline evidence does not match this firmware')
        for name in ('final-offline-verification.json','delivery-critical-arm.log','final-dng-components.log','delivery-node.log','final-reviewed-related-arm.log','final-texture-preservation.json','source-freeze-delivery.json','canonical-film-preflight.json'):
            files['06_DIAGNOSTICS/离线验证/'+name]=(evidence/name).read_bytes()
        files['06_DIAGNOSTICS/离线验证/independent-dng-review.md']=(evidence/'evidence/independent-dng-review.md').read_bytes()
        for name in ('delivery-identity-logtag-equivalence.json','delivery-identity-logtag-equivalence.md','delivery-strict-identity-equivalence.json'):
            files['06_DIAGNOSTICS/离线验证/'+name]=(evidence/'evidence'/name).read_bytes()
    provenance = {'label':'R21 cursor selection and stable crop mask, Live unavailable',
        'baseCommit':revision,'sourceDirty':bool(source_patch),'sourcePatchSha256':sha(source_patch),
        'diagnosticFilePrefix':'R20','nativeDebug':True,
        'serviceDiagnostics':True,'debugScope':native['debug_scope'],'captureProfileEnabled':bool(native.get('capture_profile')),'liveAvailable':False,'cameraTested':False,'fixConfirmed':False,
        'identity':identity,'firmwareSha256':sha(firmware),'serviceSha256':sha(elf),
        'apkVersion':'1.2.15','apkSha256':sha(apk_bytes),'configurationSha256':receipt.get('configuration_sha256'),
        'nativeSourceFingerprint':receipt.get('runtime_source_sha256'),'serviceSourceFingerprint':service['sourceFingerprint'],
        'debugLog':native['debug_log'],'stackBoundBytes':service['reachableStackBoundBytes'],
        'staticStagingBytes':service['stagingStaticBytes']}
    if five_controls:
        provenance['label']='R22 five native film controls, cursor selection and stable crop mask, Live unavailable'
        provenance['filmAdjustments']=native['film_adjustments']
    if white_balance:
        provenance['label']='R23 per-film native white balance, five controls, cursor and crop fixes, Live unavailable'
        provenance['perFilmWhiteBalance']=white_balance
    if iteration in ('R24','R25'):
        provenance['label']='R24 slider responsiveness and retained WB return controller'
        provenance['diagnosticIteration']='R24'
    if iteration=='R25':
        provenance.update(label='R25 native DNG filter isolation and retained R24 controls fixes',diagnosticIteration='R25',dngFilter=native['dng_filter'])
    if iteration=='R26':
        provenance.update(label='R26 centered focal crop between native DNG/JPEG passes',diagnosticIteration='R26',dngFilter=native['dng_filter'])
    if r28:
        evidence=candidate.parent
        summary=json.loads((evidence/'final-offline-verification.json').read_text())
        contract=(ROOT/'contracts/extensions-r28.json').read_bytes()
        digest=sha(json.dumps(json.loads(contract),sort_keys=True,separators=(',',':')).encode())
        with zipfile.ZipFile(apk) as app:
            need(digest.encode() in app.read('lib/arm64-v8a/libapp.so') and digest.encode() in elf,
                 'R28 service and GRemote protocol hash differ')
        need(summary['firmwareSha256']==sha(firmware) and summary['apkSha256']==sha(apk_bytes)
             and summary['assistPassed']>=9 and summary['criticalArmPassed']>=19 and
             summary['dngComponentPassed']>=64 and summary['identicalTextureAssets']==85 and
             summary['controlsPassed']>=112 and summary['flutterPassed']>=826 and
             summary['cameraTested'] is False, 'R28 verification evidence missing')
        files['06_DIAGNOSTICS/read_gr3_debug_log.py']=(ROOT/'scripts/read_gr3_debug_log.py').read_bytes()
        files['06_DIAGNOSTICS/测试记录.md']=guide.read_bytes()
        for name in ('final-offline-verification.json','assist.log','controls.log','critical-arm.log',
                     'dng-components.log','diagnostic-arm.log','node-tests.log','texture-preservation.json'):
            files['06_DIAGNOSTICS/离线验证/'+name]=(evidence/name).read_bytes()
        files['provenance/extensions-r28.json']=contract
        files['provenance/gremote.patch']=(evidence/'gremote.patch').read_bytes()
        provenance.update(label='R28 GR III dim AF, battery percentage and GRemote controls',
            diagnosticIteration='R28',dngFilter=native['dng_filter'],apkVersion='1.2.16+53',
            gremoteBase=summary['gremoteBase'],extensionContractHash=digest,
            status='WAITING_FOR_USER_VALIDATION')
    if series:
        need(film_audit['count']==74 and set(range(335,345))<=set(film_audit['ids'])
             and native.get('leica_native') and 'm10v_camera_library_expiry' in native['symbols'],
             'R29 series missing from the native bundle')
        need(summary['seriesPassed']>0 and summary['pipelinePassed']>0, 'Missing R29 ISP regression')
        for name in ('series.log','pipeline.log','supplement.log','icons.log','loopback.log'):
            files['06_DIAGNOSTICS/离线验证/'+name]=(evidence/name).read_bytes()
        provenance.update(label='R29.1 GR III JPEG fallback and series icons',
                          diagnosticIteration='R29', apkVersion='1.2.17+54')
    if iteration=='R30':
        for name in ('expiry-all.log','expiry-matrix.py','controls-first.log','host-apple.log'):
            files['06_DIAGNOSTICS/离线验证/'+name]=(evidence/name).read_bytes()
        provenance.update(label='R30 GR III expired film controls',diagnosticIteration='R30')
    files['构建来源.json']=(json.dumps(provenance,ensure_ascii=False,indent=2)+'\n').encode()
    manifest={'schema':'m10v-gr3-controls-diagnostic-package/v1',**provenance,
              'files':{name:{'sha256':sha(data),'bytes':len(data)} for name,data in files.items()}}
    files['manifest.json']=(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n').encode()
    files['SHA256SUMS']=''.join(f'{sha(data)}  {name}\n' for name,data in sorted(files.items())).encode()
    created=False
    try:
        with output.open('xb') as stream:
            created=True
            os.chmod(output,0o600)
            with zipfile.ZipFile(stream,'w',zipfile.ZIP_DEFLATED) as archive:
                for name,data in files.items():archive.writestr(name,data)
        with zipfile.ZipFile(output) as archive:
            need(archive.testzip() is None and all(archive.read(name)==data for name,data in files.items()), 'ZIP readback differs')
    except BaseException:
        if created:output.unlink(missing_ok=True)
        raise
    return {'zip':str(output.resolve()),'sha256':sha(output.read_bytes()),'firmwareSha256':sha(firmware),
            'serviceSha256':sha(elf),'apkSha256':sha(apk_bytes),'verifiedHooks':receipt['verified_hooks'],
            'liveAvailable':False,'diagnosticsEnabled':True,'cameraTested':False,'fixConfirmed':False}

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('candidate','apk','output'):parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--iteration',choices=['R24','R25','R26','R28','R29','R30'])
    args=parser.parse_args()
    print(json.dumps(package(args.candidate,args.apk,args.output,iteration=args.iteration),ensure_ascii=False,indent=2))

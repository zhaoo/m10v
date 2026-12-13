"""Assemble the GR III formal offline roll release, with Live unavailable and no logs."""
import argparse, json, os, re, struct, tempfile, zipfile
from pathlib import Path
from package_gremote_connection import ROOT, STARTUP_TTL, _audit_elf, _candidate, _film_pack, build_service, need, sha
from package_gr3_roll_log import android_apk

SERVICE_SH = b'''#!/bin/sh
base=/media/storage1/SCRIPT/MCW1101
if mkdir /tmp/m10v-companion-1101.lock 2>/dev/null; then
 ( "$base/SERVICE.BIN" ) </dev/null >/dev/null 2>&1 &
fi
exit 0
'''
FORBIDDEN = (b'R17WORK.TXT', b'R17FAULT.TXT', b'R17_ELF_ENTRY', b'R16WORK.TXT', b'R16FAULT.TXT', b'm10v-worker-1101.log', b'R16_ELF_ENTRY', b'ROLL_DIAG', b'ROLL_SD', b'R19_REVIEW', b'R19_STAGE', b'R19_BANK')

def package(candidate, apk, output, release_name=None):
    candidate, apk, output = Path(candidate), Path(apk), Path(output)
    need(not output.exists(), 'output already exists')
    receipt, firmware, native, identity = _candidate(candidate)
    need(native.get('roll_capture') and native.get('menu_hub'), 'formal release requires offline roll and menu')
    need(native['companion']['extensions']['features'].get('live', False) is False,
         'formal release must disable native Live')
    need(not any(name.startswith('m10v_live_device_') or name.startswith('m10v_live_camera_') for name in native['symbols']),
         'Live producer or allocator remains linked')
    need(native.get('debug_mode') is False and native['companion'].get('debug_mode') is False,
         'debug firmware is prohibited')
    need(not native['roll_capture'].get('review_diagnostic') and not native['roll_capture'].get('review_handoffs') and
         not any(name in native['symbols'] for name in ('m10v_roll_camera_jpeg_wait', 'm10v_roll_camera_jpeg_return', 'm10v_roll_camera_review')),
         'diagnostic capture observers remain linked')
    dng = native.get('dng_filter')
    menu_version = dng.get('artwork_version') if dng else 8
    need(menu_version in (8, 9) and (not dng or menu_version == 9 and dng.get('pipeline_ready') is True),
         'unsupported formal menu or DNG contract')
    if release_name == 'R30':
        need(menu_version == 9 and 'm10v_camera_library_expiry' in native['symbols']
             and native['resources']['texts'][-2:] == ['Bubblegum','Apollo'], 'R30 runtime mismatch')
        menu_version = 11
    menu = (ROOT/f'web/gr3/MENU-R{menu_version}.M10').read_bytes()
    menu_meta = json.loads((ROOT/f'web/gr3/MENU-R{menu_version}.json').read_text())
    need(sha(menu) == menu_meta['sha256'] and struct.unpack_from('<4sIII', menu) ==
         (b'MN11' if menu_version==11 else f'MNU{menu_version}'.encode(), menu_version, menu_meta['record_count'], len(menu)),
         'menu resource differs')
    if release_name is not None:
        need(re.fullmatch(r'R[0-9]+', release_name) is not None, 'invalid formal release name')
    with tempfile.TemporaryDirectory(prefix='gr3-formal-') as temporary:
        work = Path(temporary)
        service = build_service(work/'service', candidate_dir=candidate, hotspot_pairing=True,
            catalog_hash=identity['catalogHash'], renderer_hash=identity['rendererHash'], diagnostics=False)
        elf = (work/'service/m10v-companion.elf').read_bytes()
        _audit_elf(elf)
        need(service['firmwareSha256'] == sha(firmware) and service['serviceSha256'] == sha(elf), 'service identity differs')
        need(service['diagnosticsEnabled'] is False and service['liveEnabled'] is False and
             not any(marker in elf for marker in FORBIDDEN) and
             not re.search(rb'R[0-9]+(?:WORK|FAULT|BOOT|RAM|TTL)\.TXT|R[0-9]+_(?:ELF_ENTRY|ENTRY_BEFORE_SD)', elf),
             'diagnostic or Live service is prohibited')
        need(service['reachableStackBoundBytes'] <= 4096 and service['stagingStaticBytes'] + 4096 <= 65536,
             'service memory budget exceeded')
        films, film_audit = _film_pack(work, identity)
        apk_bytes = android_apk(apk, identity, service)
    title = 'M10V GR III 2.10'+(f' {release_name}' if release_name else '')+' 正式完整包'
    instructions = title + '''
仅适用于 GR III 官方 2.10 基线，不适用于 IIIx、IV 或其他机型。
Live 暂不可用，已关闭采集、缓存分配与接口；历史 Live 配置保留但不生效。胶卷模式、离线计数及锁定继续保留。
ADJ 高亮胶卷的 Fn 设置绑定所选胶卷，不影响其他槽。拍摄中的胶卷锁定本卷画幅；请先暂停或收卷再切换 XPan/Half。Half 需先在效果中开启半格。

安装前关机，备份 SD 卡、原固件、SCRIPT/STARTUP.TTL、M10V 目录及自定义 LUT。
1. 按 GR III 固件升级流程使用 01_FIRMWARE/SD_ROOT/fwdc239b.bin，完成后关机并移走卡根目录的升级 BIN。
2. 将 02_SERVICE/SD_ROOT 的 SCRIPT 内容合并到卡中，替换 M10V 的 SERVICE.BIN / SERVICE.SH。STARTUP.TTL 中旧的 M10V/R20 诊断启动段须替换为本包普通启动段，不要同时保留；其他插件命令继续保留，不覆盖整个 SCRIPT。
3. 将 03_FILMS/SD_ROOT/M10V/FILMS.M10 和 04_MENU/SD_ROOT/M10V/MENU.M10 放到卡的 M10V 目录；保留自定义 LUT 和个人配置。
4. Android 安装 05_ANDROID/GRemote.apk。相机开机后连接相机 Wi-Fi，再打开 App。
相机须已启用 SD 脚本；服务每次开机只启动一次。异常时关机重开，勿在同次开机热重启。
本包默认不生成启动、工作、故障、RAM 或 TTL 诊断日志，不自动写卡或刷机。旧诊断文件不会自动删除，其存在不代表本包仍在写日志。
恢复：关机后恢复备份的 STARTUP.TTL 和固件，仅撤除本包 MCW1101 服务；保留其他插件、设置和照片。
恢复旧版本时，请同时恢复备份中与旧固件匹配的服务文件。
'''
    if release_name == 'R30':
        need(film_audit['count']==74 and set(range(335,345))<=set(film_audit['ids']), 'R30 films missing')
        need(sha(apk_bytes)=='99f4522e0759b751d10cb4478c0033235a5c50eded22abe9eb8837097837ea8a','R30 app mismatch')
        instructions += '''
R30 请成套安装 R11 菜单、胶卷库、服务、固件与 GRemote 1.2.17。回退旧版请同时恢复升级前的配置备份。
过期胶卷在 M10V → 效果内设置，适用于支持的内置扩展胶卷。ADJ 使用 Bubblegum 和 Apollo 短名称。
RAW+JPEG 关闭 DNG 滤镜时，若无法分离预览，DNG 内嵌预览可能随 JPEG 着色，RAW 感光数据不变。
实机验收对应带诊断的 R30。正式包关闭诊断后重编译，已进行离线检查。
'''
    if release_name == 'R27':
        instructions += '''
R27 修复 DNG 滤镜关闭时的裁剪回退。RAW+JPEG 需要在首遍处理前回退时，相机恢复原厂单遍流程。
升级后可关闭 DNG 滤镜，重新拍摄 35mm 和 50mm RAW+JPEG，核对即时回放、相机相册及原始文件。
若某张照片进入原厂回退，该张 JPEG 和 DNG 均使用原厂色彩。R27 的裁剪效果待真机复测。
'''
    files = {'开始前必读.txt': instructions.encode(),
        '01_FIRMWARE/SD_ROOT/fwdc239b.bin':firmware,
        '02_SERVICE/SD_ROOT/SCRIPT/STARTUP.TTL':STARTUP_TTL,
        '02_SERVICE/SD_ROOT/SCRIPT/MCW1101/SERVICE.SH':SERVICE_SH,
        '02_SERVICE/SD_ROOT/SCRIPT/MCW1101/SERVICE.BIN':elf,
        '03_FILMS/SD_ROOT/M10V/FILMS.M10':films,
        '04_MENU/SD_ROOT/M10V/MENU.M10':menu,
        '05_ANDROID/GRemote.apk':apk_bytes}
    manifest = {'schema':'m10v-gr3-formal-package/v1','model':'GR III','firmwareVersion':'2.10',
        'liveAvailable':False,'diagnosticsEnabled':False,'identity':identity,
        'sourceFingerprint':service['sourceFingerprint'],'firmwareSha256':sha(firmware),
        'nativeSourceFingerprint':receipt.get('runtime_source_sha256'),
        'integrationSourceFingerprint':receipt.get('integration_source_sha256'),
        'configurationSha256':receipt.get('configuration_sha256'),'menuVersion':menu_version,
        'serviceSha256':sha(elf),'stackBoundBytes':service['reachableStackBoundBytes'],
        'staticStagingBytes':service['stagingStaticBytes'],'cameraTested':False,
        'files':{name:{'sha256':sha(data),'bytes':len(data)} for name,data in files.items()}}
    if release_name is not None:
        manifest['releaseName'] = release_name
    files['manifest.json']=(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n').encode()
    files['SHA256SUMS']=''.join(f'{sha(data)}  {name}\n' for name,data in sorted(files.items())).encode()
    try:
        with output.open('xb') as stream:
            os.chmod(output,0o600)
            with zipfile.ZipFile(stream,'w',zipfile.ZIP_DEFLATED) as archive:
                for name,data in files.items():archive.writestr(name,data)
        with zipfile.ZipFile(output) as archive:
            need(archive.testzip() is None, 'archive CRC failed')
            for name,data in files.items():need(archive.read(name)==data,'archive readback failed')
    except BaseException:
        output.unlink(missing_ok=True)
        raise
    return {'path':str(output.resolve()),'sha256':sha(output.read_bytes()),'bytes':output.stat().st_size,
            'firmwareSha256':sha(firmware),'serviceSha256':sha(elf),'identity':identity,
            'stackBoundBytes':service['reachableStackBoundBytes'],'staticStagingBytes':service['stagingStaticBytes']}

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--candidate',type=Path,required=True)
    parser.add_argument('--apk',type=Path,required=True)
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--release-name')
    args=parser.parse_args()
    print(json.dumps(package(args.candidate,args.apk,args.out,args.release_name),ensure_ascii=False,indent=2))

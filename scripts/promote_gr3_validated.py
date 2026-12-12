"""Promote a specifically user-validated package without changing camera payloads."""
import argparse,hashlib,json,zipfile
from pathlib import Path
PAYLOADS=('01_FIRMWARE/SD_ROOT/fwdc239b.bin','02_SERVICE/SD_ROOT/SCRIPT/STARTUP.TTL','02_SERVICE/SD_ROOT/SCRIPT/MCW1101/SERVICE.SH','02_SERVICE/SD_ROOT/SCRIPT/MCW1101/SERVICE.BIN','03_FILMS/SD_ROOT/M10V/FILMS.M10','04_MENU/SD_ROOT/M10V/MENU.M10','05_ANDROID/GRemote.apk')
sha=lambda b:hashlib.sha256(b).hexdigest()
def promote(source,output,accepted_sha):
 source,output=Path(source),Path(output)
 if sha(source.read_bytes())!=accepted_sha:raise ValueError('user-validated ZIP identity differs')
 with zipfile.ZipFile(source) as z:
  if z.testzip() is not None:raise ValueError('source CRC error')
  old=json.loads(z.read('manifest.json'))
  for n,v in old['files'].items():
   b=z.read(n)
   if sha(b)!=v['sha256'] or len(b)!=v['bytes']:raise ValueError('source manifest differs')
  files={n:z.read(n) for n in PAYLOADS}
  guide=z.read('开始前必读.txt').decode().replace('测试包','正式包')
  guide=guide.replace('本包为待真机验证候选，未宣称真实成片、性能或兼容性已经验证。','用户已于本次会话确认 R25 测试包“都没问题了”。正式包沿用同一固件、服务、菜单与 App，保留已验收的必要日志；不将定性反馈扩展为未测量的性能数据。')
  files['开始前必读.txt']=guide.encode()
  files['日志解码/read_gr3_debug_log.py']=z.read('06_DIAGNOSTICS/read_gr3_debug_log.py')
  files['发布记录/离线与实机验收.md']=z.read('06_DIAGNOSTICS/测试记录.md')+b'\nUser acceptance: all issues resolved, requested formal package and production publish.\n'
 manifest={'schema':'m10v-gr3-formal-package/v1','model':'GR III','firmwareVersion':'2.10','release':'R25','diagnosticsEnabled':True,'liveAvailable':False,'cameraTested':True,'validationScope':'User confirmed current R25 GR III candidate: all issues resolved. No numeric performance claims.','validatedSourceZipSha256':accepted_sha,'firmwareSha256':old['firmwareSha256'],'serviceSha256':old['serviceSha256'],'identity':old['identity'],'payloadsUnchanged':True,'files':{n:{'sha256':sha(b),'bytes':len(b)} for n,b in files.items()}}
 if old.get('diagnosticIteration')=='R28':
  if accepted_sha!='f06edf23560e6a85ca29697b4ad4fd844858cf3782ad91fc668ab43144c0c628' or old.get('apkVersion')!='1.2.16+53':
   raise ValueError('R28 acceptance differs')
  guide=(Path(__file__).resolve().parents[1]/'docs/releases/2026-12-12-gr3-r28.md').read_bytes()
  files['开始前必读.txt']=guide
  files['发布记录/离线与实机验收.md']=guide
  manifest.update(release='R28',apkVersion=old['apkVersion'],apkSha256=old['apkSha256'],
    extensionContractHash=old['extensionContractHash'],
    validationScope='User confirmed GR III 2.10 R28 including AF, power, GRemote, capture and playback. No quantitative performance claims.',
    files={n:{'sha256':sha(b),'bytes':len(b)} for n,b in files.items()})
 files['manifest.json']=(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n').encode()
 files['SHA256SUMS']=''.join(sha(b)+'  '+n+'\n' for n,b in sorted(files.items())).encode()
 with output.open('xb') as f:
  with zipfile.ZipFile(f,'w',zipfile.ZIP_DEFLATED) as z:
   for n,b in files.items():z.writestr(n,b)
 with zipfile.ZipFile(output) as z:
  if z.testzip() is not None:raise ValueError('release CRC error')
  for n,b in files.items():
   if z.read(n)!=b:raise ValueError('release readback error')
 result={'path':str(output.resolve()),'sha256':sha(output.read_bytes()),'bytes':output.stat().st_size,'validatedSourceZipSha256':accepted_sha,'firmwareSha256':old['firmwareSha256'],'serviceSha256':old['serviceSha256'],'cameraPayloadsUnchanged':True}
 output.with_suffix(output.suffix+'.sha256').write_text(result['sha256']+'  '+output.name+'\n')
 return result
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--source',required=True);p.add_argument('--out',required=True);p.add_argument('--accepted-sha256',required=True);a=p.parse_args();print(json.dumps(promote(a.source,a.out,a.accepted_sha256),ensure_ascii=False,indent=2))

from pathlib import Path
import subprocess,tempfile,os,time
src=Path(__file__).with_name('oyo_native_reader_launcher.sh').read_text()
with tempfile.TemporaryDirectory() as d:
  d=Path(d)
  (d/'sd').mkdir()
  (d/'sd/OYO_NATIVE_TEST_76').touch()
  (d/'rwdata').mkdir()
  (d/'tmp').mkdir()
  (d/'QBookApp.sh').write_text('echo BACK_IN_QBOOKAPP >> "'+str(d/'fallback_result')+'"\n')
  # simulate card mount by changing mount command to success
  code=src.replace('if /bin/mount -t vfat -o noatime /dev/mmcblk1p1 /mnt/mmc1p1 >/dev/null 2>&1; then','if /bin/true; then')
  code=code.replace('/mnt/mmc1p1',str(d/'sd')).replace('/rwdata',str(d/'rwdata')).replace('/tmp/oyo_native_session.log',str(d/'tmp/log'))
  code=code.replace('/usr/local/qisda/bin/QBookApp.sh',str(d/'QBookApp.sh'))
  code=code.replace('/bin/umount /mnt/mmc1p1', '/bin/true')
  code=code.replace('/bin/sleep 25','/bin/sleep 0.2')
  code=code.replace('/usr/local/sbin/oyo_fastreader_arm','/bin/sleep 9')
  code=code.replace('/bin/sync','/bin/true')
  code=code.replace('/bin/umount '+str(d/'sd'),'/bin/true')
  code=code.replace(': > /tmp/oyo_safe_mode',': > '+str(d/'tmp/safe_mode'))
  path=d/'launcher.sh';path.write_text(code)
  p=subprocess.run(['/bin/sh',str(path)],capture_output=True,timeout=3)
  assert (d/'sd/OYO_NATIVE_USED_76').exists(), 'marker not consumed'
  assert not (d/'sd/OYO_NATIVE_TEST_76').exists(), 'marker still active'
  assert (d/'fallback_result').read_text().strip()=='BACK_IN_QBOOKAPP'
  log=(d/'sd/OYO_NATIVE_LOG.TXT').read_text()
  assert 'WATCHDOG:' in log and 'Returning' not in log and 'exit status:' in log, log
  assert (d/'tmp/safe_mode').exists()
  print('PASS: watchdog kill, log, one-shot flag, safe QBookApp fallback')

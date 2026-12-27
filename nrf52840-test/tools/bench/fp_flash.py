import os, sys, time, errno
from pathlib import Path
sys.path.insert(0, str(Path.cwd() / "nrf52840-test/tools"))
from check_uf2 import check
build = Path(sys.argv[1])
data = check(build)
drive = Path('/media') / Path.home().name / 'MDK-DONGLE'
if not drive.is_mount() or 'Board-ID: nRF52840-Dongle-v1' not in (drive/'INFO_UF2.TXT').read_text() or '0.2.13-42-g82464f9' not in (drive/'INFO_UF2.TXT').read_text(): raise RuntimeError('Unexpected drive')
fd=os.open(drive/'RADIO.UF2',os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_SYNC,0o644)
try:
 for i in range(0,len(data),512):
  if os.write(fd,data[i:i+512]) != 512: raise RuntimeError('short write')
  if (i//512)%200 == 0: print(i//512+1, 'records', flush=True)
except OSError as e:
 print('I/O exception after', i//512, 'of',len(data)//512, 'records',e,flush=True)
 if e.errno != errno.EIO or i+512 != len(data): raise
finally:
 os.close(fd)
print(time.strftime('%T'), 'Check that new USB and serial log appear', flush=True)

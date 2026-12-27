import time,sys,struct,collections,functools,operator
from openant.base.driver import USB2Driver
from openant.devices import ANTPLUS_NETWORK_KEY
import usb.core
s=USB2Driver()
s.open()
buf=bytearray()
counts=collections.Counter()
def log(*args): print(time.strftime("%T"),*args,flush=True)
def send(mid,payload):
 frame=bytes([164,len(payload),mid])+bytes(payload)
 s.write(frame+bytes([functools.reduce(operator.xor,frame)]))
def rx(dur):
 end=time.monotonic()+dur
 while time.monotonic()<end:
  try: buf.extend(s._in.read(4096,timeout=80))
  except usb.core.USBTimeoutError: continue
  while len(buf)>=4:
   if buf[0]!=164: del buf[0]; continue
   size=buf[1]+4
   if len(buf)<size: break
   frame=bytes(buf[:size]); del buf[:size]
   if functools.reduce(operator.xor,frame):log("bad frame");continue
   mid=frame[2]; data=frame[3:-1]
   if mid in (0x4e,0x4f,0x5d):
    counts[data[1]]+=1
    if sum(counts.values())<12 or sum(counts.values())%20==0 or data[1] in (80,81):log('rx',data.hex(' '),dict(counts))
   elif mid==0x52: log('status',data.hex(' '),['unassigned','assigned','search','tracking'][data[1]&3])
   elif mid==0x51:log('channel id',struct.unpack('<BHBB',data))
   elif mid==0x40:log('response',data.hex(' '))
   else: log(hex(mid),data.hex(' '))
try:
 send(0x4a,[0]);rx(.7)
 for mid,p in [(0x4d,[0,0x54]),(0x46,[0]+ANTPLUS_NETWORK_KEY),(0x42,[0,0,0]),(0x51,struct.pack('<BHBB',0,0,0,0)),(0x43,[0,0xc6,0x1f]),(0x45,[0,57]),(0x44,[0,255]),(0x66,[0,1]),(0x5b if '--scan' in sys.argv else 0x4b,[0])]:
  send(mid,p);rx(.12)
 for i in range(int(sys.argv[1])):
  send(0x4d,[0,0x52]);rx(.2)
  send(0x4d,[0,0x51]);rx(4.8)
 log('Counts',dict(counts))
finally:
 send(0x4a,[0]);rx(.55)
 s.close()

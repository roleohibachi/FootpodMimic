import sys, time, threading, collections, usb.core
from openant.easy.node import Node
from openant.easy.channel import Channel
from openant.devices import ANTPLUS_NETWORK_KEY
def log(*a): print(time.strftime('%T'),*a,flush=True)
if '--reset' in sys.argv:
 stick = usb.core.find(idVendor=0x0fcf,idProduct=0x1008)
 if stick: stick.reset(); time.sleep(.6)
node=Node()
counts=collections.Counter()
try:
 node.set_network_key(0,ANTPLUS_NETWORK_KEY)
 c=node.new_channel(Channel.Type.BIDIRECTIONAL_RECEIVE)
 c.set_id(12345,124,0); c.set_period(8134); c.set_rf_freq(57); c.set_search_timeout(255)
 def report(d):
  counts[d[0]] += 1
  if sum(counts.values()) <= 10 or sum(counts.values()) % 20 == 0 or d[0] in (80,81):
   log('ANT+ 12345 page',d[0],bytes(d).hex(' '), dict(counts))
 c.on_broadcast_data=report
 c.open()
 log('ANT+ RX open',node.ant_version)
 timer=threading.Timer(int(sys.argv[1]),node.stop)
 timer.daemon=True
 timer.start()
 node.start()
finally:
 log('received',dict(counts))
 node.stop()

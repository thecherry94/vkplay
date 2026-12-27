#!/bin/sh
# Are pauses the heat of the card? Twelve runs of the world, eight minutes, a line for each: how much the card slowed itself down, and which frames took more than 25 ms.
#     scripts/dev.sh gpu sh tools/measure/hot.sh
ask() { nvidia-smi --query-gpu=clocks_event_reasons_counters.hw_thermal_slowdown,clocks_event_reasons_counters.sw_thermal_slowdown,clocks_event_reasons_counters.sw_power_cap,temperature.gpu --format=csv,noheader,nounits | tr -d ' '; }
for t in 1 2 3 4 5 6 7 8 9 10 11 12; do
  a=$(ask)
  scripts/show.sh world --size 2560x1440 --benchmark $PWD/out/hot.json --frames 5000 > out/hot.txt 2>&1
  b=$(ask)
  python3 -B - "$a" "$b" <<'P'
import json,sys,re
def find(o,k):
    for v in ([o] if isinstance(o,dict) and k in o else []): return v[k]
    for v in (o.values() if isinstance(o,dict) else o if isinstance(o,list) else []):
        r=find(v,k)
        if r is not None: return r
c=find(json.load(open('out/hot.json')),'clock_each_ms')
a,b=[[float(x) for x in s.split(',')] for s in sys.argv[1:]]
slow=[(round(x),i) for i,x in enumerate(c) if x>25]
print("hw thermal +%d us, sw thermal +%d ms, power +%d ms, %d C -> %d C; pauses %s; %s" % (b[0]-a[0],(b[1]-a[1])/1000,(b[2]-a[2])/1000,a[3],b[3],slow,' '.join(re.findall(r'frame \d+ took.*',open('out/hot.txt').read()))[:170]),flush=True)
P
done

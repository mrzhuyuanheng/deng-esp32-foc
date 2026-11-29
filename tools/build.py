#!/usr/bin/env python3
"""Build an example with an activated external ESP-IDF 5.5.x installation."""
from pathlib import Path
import argparse,os,subprocess,sys
root=Path(__file__).resolve().parents[1]
names=sorted(p.parent.name for p in (root/'examples').glob('*/example.hpp'))
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('example',choices=names)
p.add_argument('--platform',choices=['esp_idf'],default='esp_idf')
p.add_argument('--board',default='dengfoc_v4')
p.add_argument('-p','--port')
p.add_argument('actions',nargs='*',default=['build'])
a=p.parse_intermixed_args()
if not a.board.replace('_','').isalnum() or not (root/'boards'/a.board/'esp_idf.cpp').is_file():p.error('Unknown board')
idf=Path(os.environ.get('IDF_PATH',''))/'tools/idf.py'
if not idf.is_file():p.error('Activate the ESP-IDF environment first.')
b=root/'build'/a.platform/a.board/a.example
cmd=[sys.executable,str(idf),'-C',str(root/'platforms/esp_idf'),'-B',str(b),'-D',f'FOC_BOARD={a.board}','-D',f'FOC_EXAMPLE={a.example}','-D',f'SDKCONFIG={b/"sdkconfig"}']
if a.port:cmd+=['-p',a.port]
raise SystemExit(subprocess.call(cmd+(a.actions or ['build'])))

"""DeskJockey DJ-28 LCD register probe via ESP32 ROM; no flash writes.

Uses GPIO register addresses from the pinned ESP32 SDK. Only the known LCD
pins are configured, while the CPU is in the ROM downloader. On exit a normal
reset restores the installed application. No eFuse, flash or NVS commands.
"""
import argparse
import json
from pathlib import Path
import sys
from datetime import datetime, timezone

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--port', required=True)
p.add_argument('--esptool-dir', type=Path, default=Path.home()/'.platformio/packages/tool-esptoolpy')
p.add_argument('--output', type=Path)
a = p.parse_args()
sys.path.insert(0,str(a.esptool_dir))
import esptool

GPIO=0x3FF44000
MUX=0x3FF49000
CS,DC,CLK,MOSI,MISO=15,2,14,13,12
mux_offsets={15:0x3C,2:0x40,14:0x30,13:0x38,12:0x34}
chip=esptool.detect_chip(a.port,115200)

def level(pin, high):
    chip.write_reg(GPIO+(0x08 if high else 0x0C),1<<pin)

def send(value):
    for bit in range(7,-1,-1):
        level(CLK,False)
        level(MOSI,bool(value&(1<<bit)))
        level(CLK,True)
    level(CLK,False)

def receive():
    value=0
    for _ in range(8):
        level(CLK,True)
        value=(value<<1)|((chip.read_reg(GPIO+0x3C)>>MISO)&1)
        level(CLK,False)
    return value

def read_register(command,length=5):
    level(CS,False)
    level(DC,False)
    send(command)
    level(DC,True)
    result=[receive() for _ in range(length)]
    level(CS,True)
    return result

def indexed_read(command,index):
    level(CS,False);level(DC,False);send(0xD9)
    level(DC,True);send(0x10+index);level(CS,True)
    level(CS,False);level(DC,False);send(command);level(DC,True)
    result=receive();level(CS,True)
    return result

try:
    if chip.CHIP_NAME!='ESP32':
        raise SystemExit('Only the original ESP32 is supported; no GPIO writes performed')
    # ROM download mode has already sampled strapping pins. Never drive MISO12.
    level(CS,True);level(DC,True);level(CLK,False);level(MOSI,False)
    for pin,offset in mux_offsets.items():
        old=chip.read_reg(MUX+offset)
        chip.write_reg(MUX+offset,(old&~(7<<12))|(2<<12)|(1<<9))
        if pin!=MISO:
            chip.write_reg(GPIO+0x530+4*pin,256)
    chip.write_reg(GPIO+0x28,1<<MISO)
    chip.write_reg(GPIO+0x24,sum(1<<pin for pin in (CS,DC,CLK,MOSI)))
    registers={}
    for cmd in (0x04,0xDA,0xDB,0xDC,0xD3):
        registers[f'{cmd:02X}']=read_register(cmd)
        print(f'{cmd:02X}: '+' '.join(f'{v:02X}' for v in registers[f'{cmd:02X}']),flush=True)
    registers['D3_indexed']=[indexed_read(0xD3,i) for i in range(4)]
    print('D3 indexed: '+' '.join(f'{v:02X}' for v in registers['D3_indexed']),flush=True)
    matches=[]
    if bytes([0x93,0x41]) in bytes(registers['D3']) or bytes([0x93,0x41]) in bytes(registers['D3_indexed']):
        matches.append('ILI9341')
    for ident in (bytes([0x85,0x85,0x52]),bytes([0x81,0x81,0xB3])):
        if ident in bytes(registers['04']):matches.append('ST7789')
    family=matches[0] if len(set(matches))==1 else 'unknown'
    result={'checked_at_utc':datetime.now(timezone.utc).isoformat(),'method':'ESP32 ROM GPIO SPI, read ID registers; no flash writes','controller_family':family,'registers':registers}
    print('DeskJockey LCD controller:',family,flush=True)
    if a.output:a.output.write_text(json.dumps(result,indent=2)+'\n')
finally:
    try:chip.hard_reset()
    finally:chip._port.close()

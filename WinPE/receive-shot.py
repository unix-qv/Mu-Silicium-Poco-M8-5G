from pathlib import Path
import struct,time,sys,datetime
import serial
from serial.tools import list_ports
from PIL import Image
MAGIC=b"KZSHOT01"
N=1080*2392
def frame(src):
    header=src.read(16)
    if len(header)!=16 or header[:8]!=MAGIC:raise ValueError("header")
    count,expected=struct.unpack_from("<II",header,8)
    if not 0<count<=N:raise ValueError("size")
    data=bytearray()
    while len(data)<count*4:
        chunk=src.read(min(count*4-len(data),16384))
        if not chunk:raise ValueError("short frame")
        data.extend(chunk)
    h=2166136261
    pixels=bytearray()
    for word, in struct.iter_unpack("<I",data):
        h=((h^word)*16777619)&0xffffffff
        pixels.extend(word.to_bytes(4,"little")[:3]*((word>>24)+1))
        if len(pixels)>N*3:raise ValueError("overflow")
    if len(pixels)!=N*3 or expected!=h:raise ValueError("checksum")
    return Image.frombytes("RGB",(1080,2392),bytes(pixels),"raw","BGR")
def receive(src,end,continuous):
    print("Press Shot on POCO. Ctrl+C to stop.",flush=True)
    while time.monotonic()<end:
        if not src.in_waiting:time.sleep(.05);continue
        try:im=frame(src)
        except ValueError as ex:
            print("Rejected",ex,flush=True);src.reset_input_buffer();continue
        out=Path(__file__).with_name(datetime.datetime.now().strftime("POCO-%Y%m%d-%H%M%S-%f.png"))
        with out.open("xb") as f:im.save(f,"PNG")
        print(out,flush=True)
        if not continuous:return
    sys.exit("No complete USB frame")
def main():
    continuous="--watch" in sys.argv
    end=time.monotonic()+(90 if continuous or len(sys.argv)==1 else float(sys.argv[1]))
    while time.monotonic()<end:
        port=next((x for x in list_ports.comports() if x.vid==0x1209 and x.pid==1 and x.serial_number=="KZSHOT01"),None)
        if not port:time.sleep(.4);continue
        try:src=serial.Serial(port.device,115200,timeout=4)
        except serial.SerialException as exc:
            if "PermissionError" in str(exc):sys.exit("COM port busy. Check existing receiver.")
            time.sleep(.5);continue
        with src:
            print("Found",port.device,flush=True)
            receive(src,float("inf") if continuous else end,continuous)
            return
    sys.exit("POCO WinPE USB not found")
if __name__=="__main__":
    try:main()
    except KeyboardInterrupt:pass
    except (OSError,serial.SerialException) as ex:sys.exit(str(ex))

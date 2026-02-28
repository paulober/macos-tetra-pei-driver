import serial, threading, time

P0="/dev/cu.tpg2200pei"
P1="/dev/cu.tpg2200aux"

def reader(name, ser):
    while True:
        try:
            b = ser.read(4096)
            if b:
                print(f"[{name}] {b!r}")
        except Exception as e:
            print(f"[{name}] read error: {e}")
            return

s0 = serial.Serial(P0,115200,timeout=0.2,write_timeout=0.5)
s1 = serial.Serial(P1,115200,timeout=0.2,write_timeout=0.5)

threading.Thread(target=reader,args=("P0",s0),daemon=True).start()
threading.Thread(target=reader,args=("P1",s1),daemon=True).start()

time.sleep(1.0)
print("SEND on P0")
s0.write(b"AT+CGMI\r")   # oder AT+CGMR, AT+CSQ, irgendwas harmloses
s0.flush()

time.sleep(2.0)
print("SEND on P1")
s1.write(b"AT+CGMM\r")
s1.flush()

time.sleep(5.0)
s0.close(); s1.close()


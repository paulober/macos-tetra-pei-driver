# pei_test.py
import serial, time

def probe(port):
    print(f"\n== {port} ==")
    ser = serial.Serial(port, 115200, timeout=0.5, write_timeout=0.5)
    try:
        ser.dtr = True
        ser.rts = True
        time.sleep(0.2)
        ser.reset_input_buffer()

        for cmd in [b"AT\r", b"ATI\r", b"AT?\r"]:
            ser.write(cmd)
            ser.flush()
            time.sleep(0.2)
            data = ser.read(4096)
            print(cmd, "->", data.decode(errors="ignore") or "<no response>")
    finally:
        ser.close()

probe("/dev/cu.tpg2200pei")
probe("/dev/cu.tpg2200aux")


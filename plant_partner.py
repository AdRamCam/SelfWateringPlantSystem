# source myenv/bin/activate 
# baud 9600
# /dev/tty.usbserial-BG02MJAQ
import serial

BAUD = 9600
PORT = "/dev/tty.usbserial-BG02MJAQ"

# Moisture threshold by plant type (%)
PLANT_THRESHOLDS = {
    "1": 20,   # Succulent
    "2": 45,   # Herb
    "3": 60,   # Fern
    "4": 50,   # Flower
    "5": 10    # DEMO (10% moisture threshold)
}

# Pump time by pot size (tenths of a second)
POT_PUMP_TIME = {
    "1": 15,    # Small -> 1.5 sec
    "2": 25,   # Medium -> 2.5 sec
    "3": 40,   # Large -> 4.0 sec
    "4": 60    # XL -> 6.0 sec
}

ser = serial.Serial(PORT, BAUD, timeout=1)
print("Connected to", PORT)

# ---------- GET PLANT TYPE ----------
while True:
    print("\nPlease enter your plant type:")
    print("1) Succulent")
    print("2) Herb")
    print("3) Fern")
    print("4) Flower")
    print("5) DEMO: 10% moisture")
    plant_type = input(">> ")

    if plant_type in PLANT_THRESHOLDS:
        break
    else:
        print("Invalid choice. Please try again.")

# ---------- GET POT SIZE ----------
while True:
    print("\nEnter the pot size:")
    print("1) Small (4\"-6\")")
    print("2) Medium (7\"-9\")")
    print("3) Large (10\"-13\")")
    print("4) Extra Large (14\"+)")
    pot_size = input(">> ")

    if pot_size in POT_PUMP_TIME:
        break
    else:
        print("Invalid choice. Please try again.")

# ---------- LOOKUP ----------
threshold = PLANT_THRESHOLDS[plant_type]
pump_time = POT_PUMP_TIME[pot_size]

# ---------- SEND TO DEVICE ----------
packet = f"{threshold},{pump_time}\n"
ser.write(packet.encode())

print("\nConfiguration sent successfully:")
print("Moisture threshold:", threshold, "%")
print("Pump time:", pump_time / 10, "seconds")

# ---------- WAIT FOR CONFIRMATION ----------
print("\nWaiting for device confirmation...")

response = ser.readline().decode().strip()

if response.startswith("OK"):
    _, th, pump = response.split(',')
    print("\nDevice confirmed settings:")
    print("Threshold:", th, "%")
    print("Pump Time:", float(pump)/10, "seconds")

else:
    print("Device reported error:", response)

ser.close()
print("Done. You may unplug the device.")

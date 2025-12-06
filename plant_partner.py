# source myenv/bin/activate 
# baud 9600
# /dev/tty.usbserial-BG02MJAQ
import serial

BAUD = 9600
PORT = "/dev/tty.usbserial-BG02MJAQ"

def run_workflow():
    # Moisture threshold by plant type (%)
    PLANT_THRESHOLDS = {
        "1": 20,   # Succulent
        "2": 45,   # Herb
        "3": 60,   # Fern
        "4": 50,   # Flower
        "5": 95,   # DEMO (95% Motor ON)
        "6": 10     # DEMO (10% Motor OFF)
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

    # Get the plant type for the moisture percentage, repeat if they enter the wrong value
    while True:
        print("\nPlease enter your plant type:")
        print("1) Succulent")
        print("2) Herb")
        print("3) Fern")
        print("4) Flower")
        print("5) DEMO: 95% Motor ON")
        print("6) DEMO: 10% Motor OFF")
        plant_type = input(">> ")

        if plant_type in PLANT_THRESHOLDS:
            break
        else:
            print("Invalid choice. Please try again.")

    # Get the pot size for the pump timing, repeat if they enter a wrong value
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

    # Store the users selections
    threshold = PLANT_THRESHOLDS[plant_type]
    pump_time = POT_PUMP_TIME[pot_size]

    # Send the data packet to the ATmega
    packet = f"{threshold},{pump_time}\n"
    ser.write(packet.encode())

    print("\nConfiguration sent successfully:")
    print("Moisture threshold:", threshold, "%")
    print("Pump time:", pump_time / 10, "seconds")

    # Wait for the response
    print("\nWaiting for device confirmation...")

    # Store the response from UART
    response = ser.readline().decode().strip()

    # Check if the response starts with OK, if it does then store the input and print them
    if response.startswith("OK"):
        _, th, pump = response.split(',')
        print("\nDevice confirmed settings:")
        print("Threshold:", th, "%")
        print("Pump Time:", float(pump)/10, "seconds")

    else:
        print("Device reported error:", response)

    # Close the Serial Port
    ser.close()
    print("\n--------Done. You may unplug the device or run again.--------\n")


# MAIN CODE #
while True:
    # Prompt user to start the program
    input("Enter any key to begin...")

    # try to connect to the serial adapter
    try:
        run_workflow()
    # Catch the program if it fails
    except Exception as e:
        print("\nERROR: Could not connect to device.")
        print("Details:", str(e))
        print("Make sure the board is plugged in and try again.\n")

    # Prompt user if they would like to run the program again again
    choice = input("Run Again? (y/n): ").lower()
    if choice != 'y':
        break



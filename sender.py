"""
Revised Sender.py 

Description: Reads pulse sensor data from PulseSensor and channeled MCP3008 ADC 
and sends it to a receiver Pi via Bluetooth.
Using RFCOMM protocol.


Author: Liam Goodemote, Noah Mathew
"""



# Necessary Libraries
import sys, time, socket # Socket library has bluetooth RFCOMM supports e.g. bluetooth address family
from gpiozero import MCP3008 # Using gpiozero library to read from MCP3008 ADC



# Global Variables
RECEIVER = "88:A2:9E:D4:81:91" # MAC Address of the receiver Pi

ADC_CHANNEL = 0                # pulse sensor signal wire is on MCP3008 CH0
SAMPLE_RATE = 200              # samples per second (receiver assumes ~100)

retry = 3              # seconds to wait before retrying connection   
interval = 1.0 / SAMPLE_RATE # 5 ms intervals

PORT = 1 # RFCOMM port number

# Function to connect to the receiver Pi
def connect(receiver):
    # Connecting to receiver pi passing in MAC address
    while True:
        try:
            # Create a Bluetooth client socket
            senderSocket = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM)
            senderSocket.connect((receiver, PORT))
            print("Connected")
            return senderSocket
        
        except OSError as e:
            print("Connection Failed")
            time.sleep(retry)


# Main Function
def main():

    sensor = MCP3008(channel=ADC_CHANNEL) # Initialize the MCP3008 ADC
    clientSocket = connect(RECEIVER) # Connect to the receiver Pi
    start = time.time()

    while True:
        #gets the sensors raw value from 0 - 1023
        value = sensor.raw_value
        now = time.time()
        packet = f"{int((now - start) * 1000)},{value}\n"
        try:
            clientSocket.sendall(packet.encode()) # Send the data to the receiver Pi, units of ms
        except OSError: # Handles dropped Bluetooth connections by closing and reconnecting
            print("Connection Failed")
            clientSocket.close()
            time.sleep(retry)
            clientSocket = connect(RECEIVER)

        time.sleep(interval)
                

if __name__ == "__main__":
    main()  
# EOF

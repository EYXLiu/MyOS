
import socket

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.settimeout(5)

message = b"test"

print("Sending:", message.decode())

# test port is 5000
sock.sendto(message, ("127.0.0.1", 5000))

try:
    data, address = sock.recvfrom(1024)
    print("Received:", data.decode())
    print("From:", address)
except socket.timeout:
    print("No response from kernel!")

sock.close()

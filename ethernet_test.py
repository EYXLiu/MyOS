import socket

GUEST_IP = "127.0.0.1"
GUEST_PORT = 1234

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.settimeout(3)

sock.sendto(b"hello from Python", (GUEST_IP, GUEST_PORT))

try:
    data, address = sock.recvfrom(1024)
    print(f"Received {data!r} from {address}")
except socket.timeout:
    print("No response from kernel")

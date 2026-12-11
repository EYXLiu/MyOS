import socket

s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

s.connect(("127.0.0.1", 1234))

print("Connected!")

s.sendall(b"Hello from Python!")

response = s.recv(1024)

print("Response:", response)

s.close()
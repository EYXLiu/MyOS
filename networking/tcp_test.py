import socket

server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
server.bind(("0.0.0.0", 8080))
server.listen(1)

print("Waiting...")
conn, addr = server.accept()

print("Connected:", addr)

conn.sendall(b"mac")

response = conn.recv(1024)

print("Received:", response.decode())

conn.close()
server.close()
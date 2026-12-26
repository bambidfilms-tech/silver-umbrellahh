"""Kawaii Manor LAN server. Run on a computer on the same Wi-Fi: python server.py"""
import socket, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("0.0.0.0", 2456))
players = {}
print("Server running on UDP 2456. Leave this window open.")
while True:
    try:
        data, addr = s.recvfrom(256)
        now = time.time()
        players = {a: v for a, v in players.items() if now - v[1] < 3}
        if len(data) != 56 or data[:4] != b"KMN1" or (addr not in players and len(players) >= 8):
            continue
        if addr not in players:
            print("Player joined:", addr[0])
        players[addr] = (data, now)
        for packet, _ in players.values():
            s.sendto(packet, addr)
    except OSError:
        continue  # a headset disconnected mid-send

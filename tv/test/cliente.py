"""Celular de mentira: toca uma melodia no receptor e mostra o estado. Uso: cliente.py IP CHAVE_HEX [segundos_max]"""
import hmac, hashlib, math, os, random, socket, struct, sys, time
ip, k = sys.argv[1], bytes.fromhex(sys.argv[2]); perda = next((float(a) for a in sys.argv[3:] if a != 'mudo'), 0)
H = lambda k, m: hmac.new(k, m, hashlib.sha256).digest()
C = lambda t: b"JMIC" + bytes([1, t])
if os.name == 'nt':
    import ctypes; ctypes.windll.winmm.timeBeginPeriod(1); ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x80)
MUDO = 'mudo' in sys.argv
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(2); D = (ip, 47800)
s.sendto(C(1), D); print("achou:", s.recv(99)[6:].rstrip(b"\0").decode())
s.sendto(C(8) + H(b"\1" * 32, b"id")[:4] + bytes(16), D); r = s.recv(99); print("chave errada recusada:", r[5] == 7 and r[6] == 3)
nP = os.urandom(16); s.sendto(C(8) + H(k, b"id")[:4] + nP, D); r = s.recv(99); assert r[5] == 9 and r[6:22] == nP
ses = H(k, b"sessao" + r[6:38])
N = {"C": 523.25, "D": 587.33, "E": 659.25, "F": 698.46, "G": 783.99, "g": 392.0}
M = "E1 E1 E2 E1 E1 E2 E1 G1 C1.5 D.5 E4 F1 F1 F1.5 F.5 F1 E1 E1 E.5 E.5 E1 D1 D1 E1 D2 G2 E1 E1 E2 E1 E1 E2 E1 G1 C1.5 D.5 E4 F1 F1 F1.5 F.5 F1 E1 E1 E.5 E.5 G1 G1 F1 D1 C4"
pcm = []
for x in M.split():
    f, n = N[x[0]], int(float(x[1:]) * .27 * 48000)
    for i in range(n):
        t = i / 48000; e = min(1, i / 200, (n - i) / 400) * math.exp(-2.2 * t)
        pcm.append(int(13000 * e * (math.sin(2*math.pi*f*t) + .35*math.sin(4*math.pi*f*t) + .15*math.sin(6*math.pi*f*t)) / 1.3))
pcm += [0] * (-len(pcm) % 240); 
if MUDO: pcm = [0] * (240 * 2000)
s.setblocking(False); W = 0; pk = [struct.pack('<240h', *pcm[i:i+240]) for i in range(0, len(pcm), 240)]; atr = []; t0 = time.perf_counter()
for q in range(len(pcm) // 240):
    while time.perf_counter() - t0 < q * .005: time.sleep(.0005)
    atr.append((time.perf_counter() - t0 - q * .005) * 1000)
    b = C(10) + struct.pack("<II", q + 1, int((time.perf_counter() - t0) * 1000)) + pk[q]
    try:
        if random.random() >= perda: s.sendto(b + H(ses, b)[:8], D)
    except BlockingIOError: pass
    if q == 50: s.sendto(b + b"x" * 8, D)
    try:
        r = s.recv(99)
        if r[5] == 11 and H(ses, r[:-8])[:8] == r[-8:]:
            ts, esp, fila, saida, perd, rec, fl = struct.unpack("<IHHHIIB", r[6:25])
            rtt = (time.perf_counter() - t0) * 1000 - ts - esp; W += 1
            if W % 8 == 1: print(f"rede {rtt:5.1f} ms | fila {fila/10:5.1f} | saida {saida/10:4.1f} | perdidos {perd} de {rec+perd} | ocupada {fl}")
    except BlockingIOError: pass
    except ConnectionResetError: pass
f = C(12) + struct.pack("<I", q + 2); s.sendto(f + H(ses, f)[:8], D); print("estados validos:", W, "| atraso do envio no PC: p99 %.1f ms, max %.1f ms" % (sorted(atr)[int(len(atr)*.99)], max(atr)))

"""Monta o receptor pra Google TV. Uso: gera.py [teste]  (teste = depurável, chave de debug)"""
import re, shutil, subprocess, sys, zipfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

AQUI = Path(__file__).resolve().parent
RAIZ = AQUI.parent.parent
SDK = Path.home() / "AppData/Local/Android/Sdk"
BT = SDK / "build-tools/37.0.0"
JAR = SDK / "platforms/android-36/android.jar"
NDK = SDK / "ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin"
JBR = Path("C:/Program Files/Android/Android Studio/jbr/bin")
ALVO = RAIZ / "build/tv_google"
TESTE = "teste" in sys.argv
VER = re.search(r'versionName="([^"]+)"', (AQUI / "AndroidManifest.xml").read_text("utf-8")).group(1)

def roda(*c):
    r = subprocess.run([str(x) for x in c], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode:
        sys.exit(f"{Path(str(c[0])).name}: {r.stdout}{r.stderr}")
    return r.stdout + r.stderr

shutil.rmtree(ALVO, ignore_errors=True)
ALVO.mkdir(parents=True)
icone = Image.open(RAIZ / "android/app/src/main/res/mipmap-xxxhdpi/ic_launcher.png").convert("RGBA")
icone.resize((96, 96), Image.LANCZOS).save(AQUI / "res/mipmap-xhdpi/icone.png")
f = Image.new("RGB", (320, 180), "#17110F")
i = icone.resize((104, 104), Image.LANCZOS)
f.paste(i, (22, 38), i)
ImageDraw.Draw(f).text((140, 90), "JordyMic", font=ImageFont.truetype("C:/Windows/Fonts/seguibl.ttf", 34), fill="#FFE9CF", anchor="lm")
f.save(AQUI / "res/drawable-nodpi/faixa.png")

abis = {"armeabi-v7a": "armv7a-linux-androideabi26", "arm64-v8a": "aarch64-linux-android26"}
for abi, alvo in abis.items():
    print(roda(NDK / "clang.exe", f"--target={alvo}", "-shared", "-fPIC", "-O2", "-s", "-Wall", "-Wextra", "-Wno-missing-field-initializers", "-Wl,-z,max-page-size=16384", AQUI / "jni/app.c", "-o", ALVO / f"{abi}.so", "-laaudio", "-llog", "-lm"), end="")
roda(BT / "aapt2.exe", "compile", "--dir", AQUI / "res", "-o", ALVO / "res.zip")
roda(BT / "aapt2.exe", "link", *(["--debug-mode"] if TESTE else []), "-I", JAR, "--manifest", AQUI / "AndroidManifest.xml", "--java", ALVO / "gen", "-o", ALVO / "base.apk", ALVO / "res.zip")
roda(JBR / "javac.exe", "-encoding", "UTF-8", "--release", "11", "-cp", JAR, "-d", ALVO / "classes", *(AQUI / "src").rglob("*.java"), *(ALVO / "gen").rglob("*.java"))
roda(JBR / "java.exe", "-cp", BT / "lib/d8.jar", "com.android.tools.r8.D8", "--release", "--min-api", "26", "--lib", JAR, "--output", ALVO, *(ALVO / "classes").rglob("*.class"))
with zipfile.ZipFile(ALVO / "base.apk", "a", zipfile.ZIP_DEFLATED) as z:
    z.write(ALVO / "classes.dex", "classes.dex")
    for abi in abis:
        z.write(ALVO / f"{abi}.so", f"lib/{abi}/libjordymic.so")
roda(BT / "zipalign.exe", "-f", "-p", "4", ALVO / "base.apk", ALVO / "alinhado.apk")
if TESTE:
    chave = ["--ks", Path.home() / ".android/debug.keystore", "--ks-pass", "pass:android"]
else:
    k = dict(l.split("=", 1) for l in (RAIZ / "android/key.properties").read_text("utf-8").splitlines() if "=" in l)
    k = {a.strip(): b.strip() for a, b in k.items()}
    (ALVO / "s").write_text(k["storePassword"] + "\n", "utf-8"); (ALVO / "c").write_text(k["keyPassword"] + "\n", "utf-8")
    chave = ["--ks", RAIZ / "android/app" / Path(k["storeFile"]).name, "--ks-key-alias", k["keyAlias"], "--ks-pass", f"file:{ALVO / 's'}", "--key-pass", f"file:{ALVO / 'c'}"]
saida = RAIZ / f"build/JordyMic-TV-{VER}{'-teste' if TESTE else ''}.apk"
try:
    roda(JBR / "java.exe", "-jar", BT / "lib/apksigner.jar", "sign", "--v4-signing-enabled", "false", *chave, "--out", saida, ALVO / "alinhado.apk")
finally:
    for a in "sc": (ALVO / a).unlink(missing_ok=True)
print(saida, saida.stat().st_size)

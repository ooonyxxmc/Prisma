"""Compila o Prisma Manager e o teste do nucleo, com o mesmo clang do Tests/build.py, numa pasta fora do repositorio.

uso: python -I Installer/Manager/compilar.py [--saida PASTA] [--testar NOVO.vst3 VELHO.vst3 DLL_ALHEIA]
Grava PrismaManager.exe (janela, sem administrador; pede UAC so na troca) e teste_manager.exe.
--testar roda o teste do nucleo em pastas temporarias (nunca no destino real) e devolve o codigo dele.
"""
import argparse, os, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

AQUI = Path(__file__).resolve().parent


def find_cxx():
    """O clang do Tests/build.py no repositorio de desenvolvimento; fora dele, PRISMA_CXX ou o llvm-mingw do PATH."""
    sys.path.insert(0, str(AQUI.parents[1] / "Tests"))
    try:
        import build
        return build.find_cxx()
    except ImportError:
        pass
    for c in (os.environ.get("PRISMA_CXX"), shutil.which("x86_64-w64-mingw32-clang++"), shutil.which("clang++")):
        if c:
            return c
    sys.exit("Nenhum compilador encontrado: instale o llvm-mingw ou defina PRISMA_CXX")

VERSAO = (1, 0, 0, 0)
MANIFESTO = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
 <assemblyIdentity type="win32" name="OnyxMC.PrismaManager" version="1.0.0.0" processorArchitecture="amd64"/>
 <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>
  <requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security></trustInfo>
 <dependency><dependentAssembly><assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0"
  processorArchitecture="amd64" publicKeyToken="6595b64144ccf1df" language="*"/></dependentAssembly></dependency>
 <application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings>
  <dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">PerMonitorV2</dpiAwareness>
  <activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>
 </windowsSettings></application>
 <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1"><application>
  <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/></application></compatibility>
</assembly>
"""


def recursos(out):
    """.res com VERSIONINFO e manifesto (comctl 6, DPI por monitor, asInvoker): dispensa o compilador de recursos."""
    pad = lambda b: b + b"\0" * (-len(b) % 4)

    def node(key, value=b"", words=None, kids=()):
        body = pad(b"\0" * 6 + (key + "\0").encode("utf-16le")) + value
        for k in kids:
            body = pad(body) + k
        return struct.pack("<HHH", len(body), len(value) if words is None else words, 0 if words is None else 1) + body[6:]

    v = ".".join(map(str, VERSAO[:3]))
    vals = {"CompanyName": "OnyxMC", "LegalCopyright": "Prisma, desenvolvido por OnyxMC. GPL-3.0", "ProductName": "Prisma Manager",
            "FileDescription": "Prisma Manager", "InternalName": "PrismaManager", "OriginalFilename": "PrismaManager.exe", "ProductVersion": v, "FileVersion": v}
    txt = [node(k, (x + "\0").encode("utf-16le"), len(x) + 1) for k, x in vals.items()]
    hi, lo = VERSAO[0] << 16 | VERSAO[1], VERSAO[2] << 16 | VERSAO[3]
    fixed = struct.pack("<13I", 0xFEEF04BD, 0x10000, hi, lo, hi, lo, 0x3F, 0, 0x40004, 1, 0, 0, 0)
    ver = node("VS_VERSION_INFO", fixed, None, [node("StringFileInfo", b"", 0, [node("041604B0", b"", 0, txt)]),
                                                node("VarFileInfo", b"", 0, [node("Translation", struct.pack("<HH", 0x0416, 1200))])])
    man = MANIFESTO.encode("utf-8")
    entry = lambda n, kind, name, flags, lang: struct.pack("<IIHHHHIHHII", n, 32, 0xFFFF, kind, 0xFFFF, name, 0, flags, lang, 0, 0)
    out.write_bytes(entry(0, 0, 0, 0, 0) + entry(len(ver), 16, 1, 0x30, 0x0416) + pad(ver) + entry(len(man), 24, 1, 0x30, 0x0409) + pad(man))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--saida", type=Path, default=Path(tempfile.gettempdir()) / "prisma-manager")
    ap.add_argument("--testar", nargs=3, metavar=("NOVO", "VELHO", "ALHEIA"))
    a = ap.parse_args()
    a.saida.mkdir(parents=True, exist_ok=True)
    cxx = find_cxx()
    comum = [cxx, "-std=c++20", "-O2", "-municode", "-D_WIN32_WINNT=0x0A00", "-DWINVER=0x0A00", "-DUNICODE", "-D_UNICODE", "-static", "-s", "-Wl,--no-insert-timestamp"]
    res = recursos(a.saida / "manager.res")
    alvos = [("PrismaManager.exe", AQUI / "manager.cpp", ["-mwindows", str(res), "-lcomctl32", "-lshell32", "-lole32", "-luser32", "-lgdi32"]),
             ("teste_manager.exe", AQUI / "teste_manager.cpp", [])]
    alvos = [x for x in alvos if x[1].is_file()]  # o teste do nucleo so existe no repositorio de desenvolvimento
    for nome, fonte, extra in alvos:
        r = subprocess.run([*comum, str(fonte), "-o", str(a.saida / nome), *extra, "-lbcrypt", "-lversion"], capture_output=True, text=True)
        print(("PASS " if r.returncode == 0 else "FAIL ") + nome)
        if r.returncode:
            print(r.stderr[-4000:])
            return 1
    if a.testar:
        trabalho = Path(tempfile.mkdtemp(prefix="prisma-manager-teste-"))
        r = subprocess.run([str(a.saida / "teste_manager.exe"), *a.testar, str(trabalho)], capture_output=True, text=True, encoding="utf-8", errors="replace")
        print(r.stdout[-6000:])
        return r.returncode
    return 0


if __name__ == "__main__":
    sys.exit(main())

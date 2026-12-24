"""Compila os onze plugins Prisma (VST3, Windows 64 bits) com clang/llvm-mingw.

uso: python build.py [--only eq,comp] [--jobs 8] [--work PASTA]
O compilador vem de PRISMA_CXX ou do PATH (x86_64-w64-mingw32-clang++ ou clang++).
Os .vst3 saem em <work>/vst3 (padrao: build/vst3). O JUCE em ThirdParty/ nunca e alterado: as duas
correcoes de compatibilidade com clang recente sao aplicadas numa copia, dentro de <work>.
"""
import argparse, concurrent.futures as cf, os, re, shutil, struct, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent
JUCE = ROOT / "ThirdParty" / "JUCE-7.0.12"
SRC = ROOT / "Plugins"
PLUGINS = ["OnyxPrismaSaturationTape1", "OnyxPrismaEQ14", "OnyxPrismaComp14", "OnyxPrismaLimit1",
           "OnyxPrismaClip1", "OnyxPrismaReverb1", "OnyxPrismaDelay1", "OnyxInton1",
           "OnyxPrismaDeEsser1", "OnyxPrismaAir1", "OnyxPrismaTape1"]
MODULES = ["gui_basics", "graphics", "audio_processors", "gui_extra", "core", "audio_basics",
           "data_structures", "events"]
LIBS = ("winmm wininet ole32 oleaut32 uuid gdi32 comdlg32 comctl32 shlwapi version imm32 dwmapi ws2_32 "
        "rpcrt4 winhttp windowscodecs dwrite d2d1 d3d11 dxgi dxguid propsys setupapi bcrypt").split()


def find_cxx():
    env = os.environ.get("PRISMA_CXX")
    if env:
        return env
    for nome in ("x86_64-w64-mingw32-clang++", "clang++"):
        achado = shutil.which(nome)
        if achado:
            return achado
    sys.exit("Nenhum compilador encontrado: instale o llvm-mingw ou defina PRISMA_CXX")


def run(cmd, log, cwd=None):
    t = time.time()
    p = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True, errors="replace")
    Path(log).write_text(" ".join(map(str, cmd)) + "\n\n" + p.stdout + p.stderr, encoding="utf-8")
    return p.returncode, time.time() - t

# Compatibilidade do JUCE 7.0.12 com clang/libc++ recentes. Nenhuma das trocas toca em DSP.
PATCHES = [
    ("juce_audio_basics/buffers/juce_AudioSampleBuffer.h", "std::alignment_of_v<Type>", "alignof (Type)"),
    ("juce_audio_processors/processors/juce_AudioPluginInstance.h",
     "    template <size_t numLayouts>\n    AudioPluginInstance (const short channelLayoutList[numLayouts][2]) : AudioProcessor (channelLayoutList) {}\n",
     ""),
]


def patch(modules):
    for rel, old, new in PATCHES:
        f = modules / rel
        st = f.stat()
        text = f.read_bytes().decode("utf-8").replace("\r\n", "\n")
        if text.count(old) != 1:
            sys.exit(f"FAIL patch {rel}: trecho esperado nao encontrado")
        f.write_bytes(text.replace(old, new).encode("utf-8"))
        os.utime(f, ns=(st.st_atime_ns, st.st_mtime_ns))


def version_res(rc, out):
    """Converte version.rc em .res (VERSIONINFO): dispensa o compilador de recursos, que nao existe aqui."""
    text = rc.read_text(encoding="utf-8")
    ver = [int(v) for v in re.search(r"FILEVERSION (\d+),(\d+),(\d+),(\d+)", text).groups()]
    # A versao do Windows (usada pelo instalador para recusar downgrade) tem que ser a mesma de config.h
    cfg = (rc.parent / "config.h").read_text(encoding="utf-8")
    want = re.search(r'JucePlugin_VersionString "(\d+)\.(\d+)\.(\d+)"', cfg)
    if want and ver[:3] != [int(x) for x in want.groups()]:
        raise SystemExit(f"{rc}: FILEVERSION {ver[:3]} diferente de config.h {want.groups()}")
    for key in ("ProductVersion", "FileVersion"):
        got = re.search(rf'VALUE "{key}", "([\d.]+)"', text)
        if want and got and got.group(1) != ".".join(want.groups()):
            raise SystemExit(f"{rc}: {key} {got.group(1)} diferente de config.h")
    pad = lambda b: b + b"\0" * (-len(b) % 4)

    def node(key, value=b"", words=None, kids=()):
        head = pad(b"\0" * 6 + (key + "\0").encode("utf-16le"))
        body = head + value
        for k in kids:
            body = pad(body) + k
        return struct.pack("<HHH", len(body), len(value) if words is None else words, 0 if words is None else 1) + body[6:]

    txt = [node(k, (v + "\0").encode("utf-16le"), len(v) + 1) for k, v in re.findall(r'VALUE "(\w+)", "([^"]*)"', text)]
    hi, lo = ver[0] << 16 | ver[1], ver[2] << 16 | ver[3]
    fixed = struct.pack("<13I", 0xFEEF04BD, 0x10000, hi, lo, hi, lo, 0x3F, 0, 0x40004, 2, 0, 0, 0)
    data = node("VS_VERSION_INFO", fixed, None, [node("StringFileInfo", b"", 0, [node("041604B0", b"", 0, txt)]),
                                                  node("VarFileInfo", b"", 0, [node("Translation", struct.pack("<HH", 0x0416, 1200))])])
    entry = lambda n, kind, name, flags, lang: struct.pack("<IIHHHHIHHII", n, 32, 0xFFFF, kind, 0xFFFF, name, 0, flags, lang, 0, 0)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(entry(0, 0, 0, 0, 0) + entry(len(data), 16, 1, 0x30, 0x0416) + pad(data))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--work", type=Path, default=ROOT / "build")
    a = ap.parse_args()
    sel = [p for p in PLUGINS if not a.only or any(k.lower() in p.lower() for k in a.only.split(","))]
    cxx, work = find_cxx(), a.work.resolve()
    src = work / "src"
    shutil.copytree(JUCE, src / "JUCE-7.0.12", dirs_exist_ok=True)
    for p in [*PLUGINS, "Shared"]:
        if (src / p).is_dir():  # arquivo que saiu do repositorio nao pode sobrar da compilacao anterior
            for velho in [f for f in (src / p).rglob("*") if f.is_file() and not (SRC / p / f.relative_to(src / p)).exists()]:
                velho.unlink()
        shutil.copytree(SRC / p, src / p, dirs_exist_ok=True)
    m = src / "JUCE-7.0.12" / "modules"
    patch(m)
    base = [cxx, "-std=c++17", "-O2", "-w", "-fms-extensions", "-Wno-error", "-D_WIN32_WINNT=0x0A00",
            f"-I{m}", f"-I{m / 'juce_audio_processors/format_types/VST3_SDK'}", f"-I{src / 'Shared'}"]
    shared_h = list((src / "Shared").glob("*.h"))
    jobs = []

    def add(source, obj, config, newest=()):
        obj.parent.mkdir(parents=True, exist_ok=True)
        if not obj.exists() or any(d.stat().st_mtime > obj.stat().st_mtime for d in [source, config, *newest]):
            jobs.append((obj, base + ["-include", config, "-c", source, "-o", obj]))

    shared = work / "obj" / "juce"
    ref = src / PLUGINS[0] / "src" / "config.h"
    for n in MODULES:
        add(m / f"juce_{n}" / f"juce_{n}.cpp", shared / f"{n}.o", ref)
    for p in sel:
        d, o = src / p / "src", work / "obj" / p
        add(m / "juce_audio_plugin_client" / "juce_audio_plugin_client_VST3.cpp", o / "client.o", d / "config.h")
        add(d / "Onyx.cpp", o / "Onyx.o", d / "config.h", [*d.glob("*.h"), *shared_h])
    bad = []
    with cf.ThreadPoolExecutor(a.jobs) as ex:
        futs = {ex.submit(run, c, o.with_suffix(".log")): o for o, c in jobs}
        for f in cf.as_completed(futs):
            o = futs[f]
            rc, dt = f.result()
            print(f"{'ok  ' if rc == 0 else 'ERRO'} {o.parent.name}/{o.name} {dt:.1f}s", flush=True)
            if rc:
                bad.append(o)
    out = work / "vst3"
    out.mkdir(exist_ok=True)
    for p in sel:
        objs = [shared / f"{n}.o" for n in MODULES] + [work / "obj" / p / "client.o", work / "obj" / p / "Onyx.o"]
        if any(o in bad for o in objs):
            print(f"ERRO {p}: objeto ausente (veja o .log ao lado do .o)")
            continue
        rc, dt = run([cxx, "-shared", "-static", "-s", "-o", out / f"{p}.vst3", *objs,
                      version_res(src / p / "src" / "version.rc", work / "obj" / p / "version.res"), *[f"-l{l}" for l in LIBS]],
                     out / f"{p}.link.log")
        print(f"{'ok  ' if rc == 0 else 'ERRO'} {p}.vst3 {dt:.1f}s", flush=True)
        if rc:
            bad.append(p)
    print(f"falhas: {len(bad)}" + ("" if bad else f"; plugins em {out}"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
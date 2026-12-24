// SPDX-License-Identifier: GPL-3.0-only
// Nucleo do Prisma Manager: a mesma regra do Installer/atualizar.ps1, em C++, para rodar sem PowerShell.
//   - so toca nos nomes Prisma da lista e so dentro do destino;
//   - troca so o que mudou (binario ou forma arquivo/pasta), conferindo SHA-256 antes e depois;
//   - backup conferido em <Backup>/<data-hora>/ com lote.json (o mesmo formato do .ps1: um le os lotes do outro);
//   - lote "aplicando" deixado por queda e desfeito na proxima execucao;
//   - recusa downgrade, arquivo de outro fabricante, atalho, pasta com conteudo estranho e o mesmo Prisma em outra pasta.
// Codigos: 0 feito ou nada a mudar, 1 erro com tudo como antes, 4 arquivo em uso (pendente), 5 precisa de administrador,
// 9 interrompido pelo teste.
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace manager {
namespace fs = std::filesystem;
using std::wstring;

struct Produto { const wchar_t* arquivo; const wchar_t* nome; };
inline const std::vector<Produto>& produtos() {
    static const std::vector<Produto> l = {
        {L"OnyxInton1.vst3", L"Prisma Autotune"}, {L"OnyxPrismaComp14.vst3", L"Prisma Comp"}, {L"OnyxPrismaEQ14.vst3", L"Prisma EQ"},
        {L"OnyxPrismaDelay1.vst3", L"Prisma Delay"}, {L"OnyxPrismaLimit1.vst3", L"Prisma Limit"}, {L"OnyxPrismaClip1.vst3", L"Prisma Clip"},
        {L"OnyxPrismaReverb1.vst3", L"Prisma Reverb"}, {L"OnyxPrismaSaturationTape1.vst3", L"Prisma Saturation"},
        {L"OnyxPrismaAir1.vst3", L"Prisma Air"}, {L"OnyxPrismaDeEsser1.vst3", L"Prisma De-Esser"}, {L"OnyxPrismaTape1.vst3", L"Prisma Tape"}};
    return l;
}
inline const Produto* produto(const wstring& arquivo) {
    for (auto& p : produtos()) if (!_wcsicmp(p.arquivo, arquivo.c_str())) return &p;
    return nullptr;
}

struct Erro : std::runtime_error {
    int codigo; wstring texto;
    Erro(wstring t, int c = 1) : std::runtime_error("manager"), codigo(c), texto(std::move(t)) {}
};

// ---------- texto ----------
inline std::string utf8(const wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr); return s;
}
inline wstring larga(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    wstring w(size_t(n), L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n); return w;
}
inline wstring maiusculas(wstring s) { for (auto& c : s) c = wchar_t(std::towupper(c)); return s; }
inline bool iguais(const wstring& a, const wstring& b) { return !_wcsicmp(a.c_str(), b.c_str()); }
inline wstring semBarra(wstring s) { while (s.size() > 3 && (s.back() == L'\\' || s.back() == L'/')) s.pop_back(); return s; }

// ---------- arquivos ----------
inline bool existe(const fs::path& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
inline bool atalho(const fs::path& p) { const DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT); }
// "pasta", "arquivo" ou "" (ausente)
inline wstring forma(const fs::path& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return L"";
    return (a & FILE_ATTRIBUTE_DIRECTORY) ? L"pasta" : L"arquivo";
}
inline wstring nomeBase(const fs::path& p) {
    wstring n = p.filename().wstring();
    for (const wchar_t* s : {L".novo", L".velho"}) { const size_t k = wcslen(s); if (n.size() > k && iguais(n.substr(n.size() - k), s)) n.resize(n.size() - k); }
    return n;
}
// Binario do plugin: o proprio arquivo, ou o de dentro da pasta (Contents\x86_64-win\<nome>). Pasta com qualquer coisa alem
// do binario, de Resources, desktop.ini e PlugIn.ico e recusada.
inline fs::path binario(const fs::path& p) {
    if (forma(p) != L"pasta") return p;
    const wstring nome = nomeBase(p); const fs::path bin = p / L"Contents" / L"x86_64-win" / nome;
    if (forma(bin) != L"arquivo") throw Erro(nome + L" e uma pasta sem o binario em Contents\\x86_64-win");
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(p, fs::directory_options::none, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) throw Erro(nome + L": nao foi possivel ler a pasta");
        const fs::path x = it->path();
        if (atalho(x)) throw Erro(nome + L" tem atalho dentro da pasta: " + x.wstring());
        const wstring r = x.wstring().substr(p.wstring().size() + 1);
        auto comeca = [&](const wchar_t* pre) { const size_t k = wcslen(pre); return r.size() > k && !_wcsnicmp(r.c_str(), pre, k); };
        if (forma(x) == L"pasta") {
            if (!iguais(r, L"Contents") && !iguais(r, L"Contents\\x86_64-win") && !iguais(r, L"Contents\\Resources") && !comeca(L"Contents\\Resources\\"))
                throw Erro(nome + L" tem pasta inesperada: " + r);
        } else if (!iguais(r, L"Contents\\x86_64-win\\" + nome) && !comeca(L"Contents\\Resources\\") && !iguais(r, L"desktop.ini") && !iguais(r, L"PlugIn.ico"))
            throw Erro(nome + L" tem arquivo inesperado: " + r);
    }
    return bin;
}
inline wstring sha256(const fs::path& f) {
    HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) throw Erro(L"nao foi possivel ler " + f.wstring());
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE k = nullptr; std::array<unsigned char, 32> d{}; bool ok = false;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 && BCryptCreateHash(a, &k, nullptr, 0, nullptr, 0, 0) == 0) {
        std::vector<unsigned char> buf(1 << 20); DWORD n = 0; ok = true;
        while (ReadFile(h, buf.data(), DWORD(buf.size()), &n, nullptr) && n) if (BCryptHashData(k, buf.data(), n, 0)) { ok = false; break; }
        ok = ok && BCryptFinishHash(k, d.data(), 32, 0) == 0;
    }
    if (k) BCryptDestroyHash(k); if (a) BCryptCloseAlgorithmProvider(a, 0); CloseHandle(h);
    if (!ok) throw Erro(L"SHA-256 falhou em " + f.wstring());
    wchar_t s[65]; for (int i = 0; i < 32; ++i) swprintf(s + 2 * i, 3, L"%02X", d[size_t(i)]);
    return wstring(s, 64);
}
struct Versao { wstring texto, empresa; std::array<int, 4> n{}; bool ok = false; };
inline Versao versao(const fs::path& f) {
    Versao v; DWORD z = 0; const DWORD t = GetFileVersionInfoSizeW(f.c_str(), &z); if (!t) return v;
    std::vector<unsigned char> b(t); if (!GetFileVersionInfoW(f.c_str(), 0, t, b.data())) return v;
    VS_FIXEDFILEINFO* fi = nullptr; UINT n = 0;
    if (VerQueryValueW(b.data(), L"\\", reinterpret_cast<void**>(&fi), &n) && fi) {
        v.n = {int(HIWORD(fi->dwFileVersionMS)), int(LOWORD(fi->dwFileVersionMS)), int(HIWORD(fi->dwFileVersionLS)), int(LOWORD(fi->dwFileVersionLS))}; v.ok = true; }
    struct L { WORD lang, cp; }* tr = nullptr;
    if (VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&tr), &n) && tr && n >= sizeof(L)) {
        wchar_t q[96]; wchar_t* s = nullptr; UINT m = 0;
        swprintf(q, 96, L"\\StringFileInfo\\%04x%04x\\FileVersion", tr->lang, tr->cp); if (VerQueryValueW(b.data(), q, reinterpret_cast<void**>(&s), &m) && s) v.texto = s;
        swprintf(q, 96, L"\\StringFileInfo\\%04x%04x\\CompanyName", tr->lang, tr->cp); if (VerQueryValueW(b.data(), q, reinterpret_cast<void**>(&s), &m) && s) v.empresa = s;
    }
    if (v.texto.empty() && v.ok) v.texto = std::to_wstring(v.n[0]) + L"." + std::to_wstring(v.n[1]) + L"." + std::to_wstring(v.n[2]);
    return v;
}
// Compara textos "1.2.10" como [version] do PowerShell: numero por numero.
inline int compara(const wstring& a, const wstring& b) {
    auto partes = [](const wstring& s) { std::vector<long> r; std::wstringstream in(s); wstring x; while (std::getline(in, x, L'.')) r.push_back(wcstol(x.c_str(), nullptr, 10)); return r; };
    auto x = partes(a), y = partes(b); x.resize(4, 0); y.resize(4, 0);
    for (int i = 0; i < 4; ++i) if (x[size_t(i)] != y[size_t(i)]) return x[size_t(i)] < y[size_t(i)] ? -1 : 1;
    return 0;
}
inline bool doProjeto(const fs::path& bin) { const auto e = versao(bin).empresa; return e == L"OnyxMC" || e == L"Onyx MC Producoes"; }
inline void apaga(const fs::path& p) {
    if (!existe(p)) return; std::error_code ec; fs::remove_all(p, ec);
    if (ec || existe(p)) throw Erro(L"nao foi possivel apagar " + p.wstring(), ec.value() == ERROR_SHARING_VIOLATION ? 4 : ec.value() == ERROR_ACCESS_DENIED ? 5 : 1);
}
inline void mover(const fs::path& de, const fs::path& para) {
    if (!MoveFileExW(de.c_str(), para.c_str(), MOVEFILE_WRITE_THROUGH)) { const DWORD e = GetLastError();
        throw Erro(L"nao foi possivel mover " + de.wstring() + L" para " + para.wstring(), e == ERROR_SHARING_VIOLATION ? 4 : e == ERROR_ACCESS_DENIED ? 5 : 1); }
}
inline void copia(const fs::path& de, const fs::path& para) {
    std::error_code ec;
    if (forma(de) == L"pasta") fs::copy(de, para, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    else fs::copy_file(de, para, fs::copy_options::overwrite_existing, ec);
    if (ec) throw Erro(L"nao foi possivel copiar " + de.wstring() + L" para " + para.wstring(), ec.value() == ERROR_ACCESS_DENIED ? 5 : 1);
}
inline void escreve(const fs::path& f, const std::string& s) {
    const fs::path t = f.parent_path() / L"lote.tmp";
    { std::ofstream o(t, std::ios::binary | std::ios::trunc); o << s; if (!o) throw Erro(L"nao foi possivel gravar " + t.wstring()); }
    if (!MoveFileExW(t.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) throw Erro(L"nao foi possivel gravar " + f.wstring());
}
// Livre para escrever? 0 sim, 4 em uso, 5 sem permissao.
inline int livre(const fs::path& bin) {
    HANDLE h = CreateFileW(bin.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; }
    const DWORD e = GetLastError(); return e == ERROR_ACCESS_DENIED ? 5 : e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION ? 4 : 1;
}
inline bool podeEscrever(const fs::path& pasta) {
    const fs::path t = pasta / L".prisma-manager-teste"; HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_EXISTS; CloseHandle(h); return true;
}

// ---------- lote.json (o formato do ConvertTo-Json do atualizar.ps1) ----------
struct Item { wstring arquivo, antes, depois, versaoAntes, versaoDepois, formaAntes, formaDepois; fs::path de; };
struct Lote { wstring estado, data, destino; std::vector<Item> itens; };
namespace json {
struct Leitor {
    const std::string& s; size_t i = 0;
    void espaco() { while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n' || (unsigned char)s[i] == 0xEF || (unsigned char)s[i] == 0xBB || (unsigned char)s[i] == 0xBF)) ++i; }
    [[noreturn]] void falha() { throw Erro(L"lote.json invalido"); }
    void espera(char c) { espaco(); if (i >= s.size() || s[i] != c) falha(); ++i; }
    bool ve(char c) { espaco(); return i < s.size() && s[i] == c; }
    std::optional<wstring> texto() {
        espaco(); if (s.compare(i, 4, "null") == 0) { i += 4; return std::nullopt; }
        if (i >= s.size() || s[i] != '"') falha(); ++i; std::string o;
        while (i < s.size() && s[i] != '"') {
            if (s[i] != '\\') { o += s[i++]; continue; }
            if (++i >= s.size()) falha(); const char e = s[i++];
            if (e == 'u') { if (i + 4 > s.size()) falha(); const unsigned u = unsigned(std::stoul(s.substr(i, 4), nullptr, 16)); i += 4;
                wchar_t w = wchar_t(u); o += utf8(wstring(1, w)); }
            else o += e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e == 'b' ? '\b' : e == 'f' ? '\f' : e;
        }
        if (i >= s.size()) falha(); ++i; return larga(o);
    }
    void pula() { // valor que nao interessa (numero, bool, objeto ou lista)
        espaco(); if (ve('"')) { texto(); return; }
        if (ve('{') || ve('[')) { const char a = s[i], f = a == '{' ? '}' : ']'; ++i; if (ve(f)) { ++i; return; }
            for (;;) { if (a == '{') { texto(); espera(':'); } pula(); if (ve(',')) { ++i; continue; } espera(f); return; } }
        while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']') ++i;
    }
};
inline wstring esc(const wstring& w) {
    std::string o = "\""; for (char c : utf8(w)) { if (c == '"' || c == '\\') o += '\\', o += c; else if ((unsigned char)c < 0x20) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; } else o += c; }
    return larga(o + "\"");
}
inline wstring campo(const wstring& v) { return v.empty() ? L"null" : esc(v); }
} // namespace json
inline Lote leLote(const fs::path& pasta) {
    std::ifstream in(pasta / L"lote.json", std::ios::binary); if (!in) throw Erro(L"sem lote.json em " + pasta.wstring());
    const std::string s((std::istreambuf_iterator<char>(in)), {}); json::Leitor r{s}; Lote l;
    r.espera('{'); if (r.ve('}')) return l;
    for (;;) {
        const wstring k = r.texto().value_or(L""); r.espera(':');
        if (k == L"itens") {
            r.espaco(); if (r.ve('{')) { r.falha(); }
            r.espera('[');
            if (!r.ve(']')) for (;;) {
                Item it; r.espera('{');
                if (!r.ve('}')) for (;;) {
                    const wstring c = r.texto().value_or(L""); r.espera(':');
                    std::map<wstring, wstring*> m = {{L"arquivo", &it.arquivo}, {L"antes", &it.antes}, {L"depois", &it.depois}, {L"versaoAntes", &it.versaoAntes},
                                                     {L"versaoDepois", &it.versaoDepois}, {L"formaAntes", &it.formaAntes}, {L"formaDepois", &it.formaDepois}};
                    if (auto f = m.find(c); f != m.end()) *f->second = r.texto().value_or(L""); else r.pula();
                    if (r.ve(',')) { ++r.i; continue; } r.espera('}'); break;
                } else ++r.i;
                l.itens.push_back(it);
                if (r.ve(',')) { ++r.i; continue; } r.espera(']'); break;
            } else ++r.i;
        } else if (k == L"estado") l.estado = r.texto().value_or(L"");
        else if (k == L"data") l.data = r.texto().value_or(L"");
        else if (k == L"destino") l.destino = r.texto().value_or(L"");
        else r.pula();
        if (r.ve(',')) { ++r.i; continue; } r.espera('}'); break;
    }
    return l;
}
inline void gravaLote(const fs::path& pasta, const Lote& l) {
    wstring o = L"{\n    \"estado\":  " + json::esc(l.estado) + L",\n    \"data\":  " + json::esc(l.data) + L",\n    \"destino\":  " + json::esc(l.destino) + L",\n    \"itens\":  [";
    for (size_t k = 0; k < l.itens.size(); ++k) { const auto& i = l.itens[k];
        o += (k ? L",\n" : L"\n") + wstring(L"                  {\n") +
             L"                      \"arquivo\":  " + json::campo(i.arquivo) + L",\n                      \"antes\":  " + json::campo(i.antes) +
             L",\n                      \"depois\":  " + json::campo(i.depois) + L",\n                      \"versaoAntes\":  " + json::campo(i.versaoAntes) +
             L",\n                      \"versaoDepois\":  " + json::campo(i.versaoDepois) + L",\n                      \"formaAntes\":  " + json::campo(i.formaAntes) +
             L",\n                      \"formaDepois\":  " + json::campo(i.formaDepois) + L"\n                  }"; }
    o += L"\n              ]\n}";
    escreve(pasta / L"lote.json", utf8(o));
}

// ---------- operacoes ----------
struct Opcoes {
    fs::path origem, destino = L"C:\\Program Files\\VstPlugins", backup;
    std::vector<fs::path> outrasPastas;
    int falharNoItem = 0, interromperNoItem = 0; // so para os testes
};
inline fs::path documentos() { wchar_t b[MAX_PATH]; const DWORD n = GetEnvironmentVariableW(L"USERPROFILE", b, MAX_PATH); return n && n < MAX_PATH ? fs::path(b) / L"Documents" : fs::path(L"."); }
inline Opcoes padrao() {
    Opcoes o; o.backup = documentos() / L"Onyx Backup";
    wchar_t b[MAX_PATH];
    if (DWORD n = GetEnvironmentVariableW(L"CommonProgramFiles", b, MAX_PATH); n && n < MAX_PATH) o.outrasPastas.push_back(fs::path(b) / L"VST3");
    if (DWORD n = GetEnvironmentVariableW(L"CommonProgramFiles(x86)", b, MAX_PATH); n && n < MAX_PATH) o.outrasPastas.push_back(fs::path(b) / L"VST3");
    return o;
}
// Inventario: o que ha no destino e no pacote, por produto.
struct Linha { const Produto* p; wstring formaInstalada, hashInstalado, versaoInstalada, empresa, hashPacote, versaoPacote, situacao; bool estranho = false; };
struct Pacote { std::vector<Item> itens; };

inline Pacote lePacote(const fs::path& origem) {
    const fs::path lista = origem / L"SHA256SUMS.txt"; std::ifstream in(lista, std::ios::binary);
    if (!in) throw Erro(L"Falta " + lista.wstring());
    Pacote pk; std::string linha;
    while (std::getline(in, linha)) {
        while (!linha.empty() && (linha.back() == '\r' || linha.back() == ' ' || linha.back() == '\t')) linha.pop_back();
        size_t a = 0; if (linha.size() >= 3 && (unsigned char)linha[0] == 0xEF) a = 3;
        if (linha.size() <= a) continue;
        const std::string h = linha.substr(a, 64); size_t i = a + 64;
        const bool hex = h.size() == 64 && std::all_of(h.begin(), h.end(), [](char c) { return isxdigit((unsigned char)c); });
        if (!hex || i >= linha.size() || (linha[i] != ' ' && linha[i] != '\t')) throw Erro(L"Linha invalida na lista: " + larga(linha));
        while (i < linha.size() && (linha[i] == ' ' || linha[i] == '\t')) ++i; if (i < linha.size() && linha[i] == '*') ++i;
        const wstring nome = larga(linha.substr(i));
        if (!produto(nome)) throw Erro(L"Arquivo fora da lista Prisma: " + nome);
        const fs::path f = origem / nome;
        if (forma(f).empty() || atalho(f)) throw Erro(L"Falta " + f.wstring());
        const wstring hash = maiusculas(larga(h));
        if (sha256(binario(f)) != hash) throw Erro(L"SHA-256 nao confere: " + nome);
        Item it; it.arquivo = nome; it.de = f; it.depois = hash; it.formaDepois = forma(f); it.versaoDepois = versao(binario(f)).texto; pk.itens.push_back(it);
    }
    if (pk.itens.empty()) throw Erro(L"Nenhum plugin Prisma em " + origem.wstring());
    return pk;
}
inline std::vector<fs::path> lotes(const Opcoes& o) {
    std::vector<fs::path> r; std::error_code ec;
    if (forma(o.backup) != L"pasta") return r;
    for (auto& e : fs::directory_iterator(o.backup, ec)) if (e.is_directory() && existe(e.path() / L"lote.json")) r.push_back(e.path());
    std::sort(r.begin(), r.end()); return r;
}

struct Saida { int codigo = 0; std::vector<wstring> linhas; fs::path lote; };

namespace detalhe {
inline void setPlugin(const fs::path& de, const fs::path& para, const wstring& hash) {
    const fs::path t = para.wstring() + L".novo", v = para.wstring() + L".velho";
    apaga(t); copia(de, t);
    if (sha256(binario(t)) != hash) { apaga(t); throw Erro(L"copia diferente do original: " + para.wstring()); }
    if (forma(t) == L"arquivo" && forma(para) == L"arquivo") {
        if (!ReplaceFileW(para.c_str(), t.c_str(), nullptr, REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr)) { const DWORD e = GetLastError(); apaga(t);
            throw Erro(L"nao foi possivel trocar " + para.wstring(), e == ERROR_SHARING_VIOLATION || e == ERROR_UNABLE_TO_REMOVE_REPLACED ? 4 : e == ERROR_ACCESS_DENIED ? 5 : 1); }
    } else if (existe(para)) {
        apaga(v); mover(para, v);
        try { mover(t, para); } catch (...) { mover(v, para); throw; }
        apaga(v);
    } else mover(t, para);
    if (sha256(binario(para)) != hash) throw Erro(L"SHA-256 nao confere depois da troca: " + para.wstring());
}
inline void desfaz(const Opcoes& o, const fs::path& pasta, Lote& l) {
    for (auto& i : l.itens) {
        const fs::path d = o.destino / i.arquivo, novo = d.wstring() + L".novo", velho = d.wstring() + L".velho";
        apaga(novo);
        if (existe(velho) && !existe(d)) mover(velho, d);
        apaga(velho);
        const wstring fa = !i.formaAntes.empty() ? i.formaAntes : !i.antes.empty() ? L"arquivo" : L"";
        if (!i.antes.empty()) {
            const bool ok = forma(d) == fa && sha256(binario(d)) == i.antes;
            if (!ok) setPlugin(pasta / i.arquivo, d, i.antes);
        } else if (!forma(d).empty() && sha256(binario(d)) == i.depois) apaga(d);
    }
    l.estado = L"desfeito"; gravaLote(pasta, l);
}
inline wstring agora(const wchar_t* f) { SYSTEMTIME t; GetLocalTime(&t); wchar_t b[32];
    if (!wcscmp(f, L"pasta")) swprintf(b, 32, L"%04d-%02d-%02d_%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    else swprintf(b, 32, L"%04d-%02d-%02dT%02d:%02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return b; }
} // namespace detalhe

// Lote "aplicando" deixado por queda ou fechamento: volta ao que havia antes.
inline std::vector<wstring> recupera(const Opcoes& o) {
    std::vector<wstring> r;
    for (auto& p : lotes(o)) { Lote l; try { l = leLote(p); } catch (const Erro&) { continue; }
        if (l.estado == L"aplicando" && iguais(semBarra(l.destino), semBarra(o.destino.wstring()))) { detalhe::desfaz(o, p, l); r.push_back(L"Lote interrompido desfeito: " + p.filename().wstring()); } }
    return r;
}

enum class Acao { Atualizar, Reparar, Restaurar, Remover };
// Plano: o que de fato muda. "alvo" e o lote (Restaurar) ou a lista de arquivos (Remover).
inline std::vector<Item> plano(const Opcoes& o, Acao a, const wstring& alvo = L"", const std::vector<wstring>& arquivos = {}) {
    if (forma(o.destino) != L"pasta") throw Erro(L"Pasta de plugins nao encontrada: " + o.destino.wstring());
    if (atalho(o.destino)) throw Erro(L"A pasta de plugins e um atalho para outro lugar: " + o.destino.wstring());
    std::vector<Item> base;
    if (a == Acao::Restaurar) {
        fs::path p = alvo;
        if (alvo.empty() || alvo == L"ultimo") { p.clear();
            for (auto& x : lotes(o)) { try { const Lote l = leLote(x); if (l.estado == L"concluido" && iguais(semBarra(l.destino), semBarra(o.destino.wstring()))) p = x; } catch (const Erro&) {} } }
        if (p.empty() || !existe(p / L"lote.json")) throw Erro(L"Nenhum lote para restaurar");
        const Lote l = leLote(p);
        if (!iguais(semBarra(l.destino), semBarra(o.destino.wstring()))) throw Erro(L"Esse lote e de outra pasta: " + l.destino);
        for (auto& i : l.itens) {
            if (!produto(i.arquivo)) throw Erro(L"Arquivo fora da lista Prisma: " + i.arquivo);
            const fs::path f = p / i.arquivo; Item it; it.arquivo = i.arquivo; it.depois = i.antes;
            if (!i.antes.empty()) { if (sha256(binario(f)) != i.antes) throw Erro(L"Backup alterado: " + f.wstring()); it.de = f; it.formaDepois = forma(f); it.versaoDepois = versao(binario(f)).texto; }
            base.push_back(it);
        }
    } else if (a == Acao::Remover) {
        for (auto& n : arquivos) { if (!produto(n)) throw Erro(L"Arquivo fora da lista Prisma: " + n); Item it; it.arquivo = n; base.push_back(it); }
    } else {
        base = lePacote(o.origem).itens;
        std::vector<wstring> dup;
        for (auto& op : o.outrasPastas) {
            if (op.empty() || forma(op) != L"pasta" || iguais(semBarra(op.wstring()), semBarra(o.destino.wstring()))) continue;
            std::error_code ec;
            for (auto it = fs::recursive_directory_iterator(op, fs::directory_options::skip_permission_denied, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (ec) break; if (it.depth() >= 2) it.disable_recursion_pending();
                for (auto& q : base) if (iguais(it->path().filename().wstring(), q.arquivo)) dup.push_back(it->path().wstring());
            }
        }
        if (!dup.empty()) { wstring s; for (auto& d : dup) s += (s.empty() ? L"" : L"; ") + d;
            throw Erro(L"O mesmo Prisma ja esta em outra pasta de plugins; o host veria dois. Remova antes: " + s); }
    }
    std::vector<Item> itens;
    for (auto& q : base) {
        const fs::path d = o.destino / q.arquivo; Item i = q; i.formaAntes = forma(d);
        if (!i.formaAntes.empty()) {
            if (atalho(d)) throw Erro(q.arquivo + L" e um atalho para outro lugar");
            const fs::path b = binario(d); i.antes = sha256(b); i.versaoAntes = versao(b).texto;
            if (i.antes != q.depois && !doProjeto(b)) throw Erro(q.arquivo + L" instalado nao foi feito por este projeto");
        }
        if (a == Acao::Reparar && i.formaAntes.empty()) continue;                 // Reparar so mexe no que ja esta instalado
        if (a == Acao::Remover && i.formaAntes.empty()) continue;
        if (i.antes == q.depois && i.formaAntes == q.formaDepois) continue;      // ja e este
        if (a != Acao::Restaurar && !i.versaoAntes.empty() && !i.versaoDepois.empty() && compara(i.versaoDepois, i.versaoAntes) < 0)
            throw Erro(q.arquivo + L": a versao instalada (" + i.versaoAntes + L") e mais nova que " + i.versaoDepois);
        itens.push_back(i);
    }
    return itens;
}
inline wstring resumo(const Item& i) {
    const Produto* p = produto(i.arquivo); wstring f;
    if (!i.formaAntes.empty() && !i.formaDepois.empty() && i.formaAntes != i.formaDepois) f = L" (" + i.formaAntes + L" -> " + i.formaDepois + L")";
    return wstring(p ? p->nome : i.arquivo.c_str()) + L": " + (i.versaoAntes.empty() ? L"ausente" : i.versaoAntes) + L" -> " + (i.versaoDepois.empty() ? L"removido" : i.versaoDepois) + f;
}
// Aplica um plano com backup conferido e lote transacional. Qualquer erro desfaz tudo.
inline Saida aplica(const Opcoes& o, const std::vector<Item>& itens) {
    Saida s;
    if (itens.empty()) { s.linhas.push_back(L"Nada a mudar: os arquivos ja sao estes."); return s; }
    for (auto& i : itens) { const fs::path d = o.destino / i.arquivo; if (forma(d).empty()) continue;
        const int r = livre(binario(d));
        if (r == 5) throw Erro(L"Sem permissao para escrever em " + o.destino.wstring() + L". Execute como administrador.", 5);
        if (r) throw Erro(i.arquivo + L" esta em uso. Feche o REAPER e o FL Studio e rode de novo.", 4); }
    if (!podeEscrever(o.destino)) throw Erro(L"Sem permissao para escrever em " + o.destino.wstring() + L". Execute como administrador.", 5);
    const fs::path base = o.backup / detalhe::agora(L"pasta"); fs::path pasta = base;
    for (int vez = 2; existe(pasta); ++vez) pasta = base.wstring() + L"_" + std::to_wstring(vez);
    std::error_code ec; fs::create_directories(pasta, ec); if (ec) throw Erro(L"nao foi possivel criar o backup em " + pasta.wstring());
    for (auto& i : itens) if (!i.antes.empty()) {
        const fs::path k = pasta / i.arquivo; copia(o.destino / i.arquivo, k);
        if (forma(k) != i.formaAntes || sha256(binario(k)) != i.antes) throw Erro(L"O backup saiu diferente do original. Nada foi trocado.");
    }
    Lote l{L"aplicando", detalhe::agora(L"data"), o.destino.wstring(), itens}; gravaLote(pasta, l);
    try {
        int n = 0;
        for (auto& i : itens) {
            ++n; const fs::path d = o.destino / i.arquivo;
            if (o.interromperNoItem == n) { s.codigo = 9; s.linhas.push_back(L"Interrompido pelo teste"); s.lote = pasta; return s; }
            if (!i.de.empty()) detalhe::setPlugin(i.de, d, i.depois); else apaga(d);
            if (o.falharNoItem == n) throw Erro(L"falha pedida pelo teste");
        }
    } catch (const Erro& e) {
        detalhe::desfaz(o, pasta, l);
        throw Erro(L"Troca desfeita, plugins anteriores de volta. Causa: " + e.texto, e.codigo);
    }
    l.estado = L"concluido"; gravaLote(pasta, l);
    for (auto& i : itens) s.linhas.push_back(resumo(i));
    s.linhas.push_back(L"Backup: " + pasta.wstring()); s.lote = pasta; return s;
}
// Tudo junto, como o .ps1: recupera lote interrompido, planeja e aplica. Erros viram codigo e texto.
inline Saida executa(const Opcoes& o, Acao a, const wstring& alvo = L"", const std::vector<wstring>& arquivos = {}) {
    Saida s;
    try {
        auto r = recupera(o); s.linhas = r;
        const auto p = plano(o, a, alvo, arquivos); Saida x = aplica(o, p);
        s.codigo = x.codigo; s.lote = x.lote; s.linhas.insert(s.linhas.end(), x.linhas.begin(), x.linhas.end());
    } catch (const Erro& e) { s.codigo = e.codigo; s.linhas.push_back(L"ERRO: " + e.texto); }
    catch (const std::exception& e) { s.codigo = 1; s.linhas.push_back(L"ERRO: " + larga(e.what())); }
    return s;
}
inline std::vector<Linha> inventario(const Opcoes& o) {
    std::vector<Linha> r; std::map<wstring, Item> pk;
    if (!o.origem.empty()) try { for (auto& i : lePacote(o.origem).itens) pk[maiusculas(i.arquivo)] = i; } catch (const Erro&) {}
    for (auto& p : produtos()) {
        Linha l; l.p = &p; const fs::path d = o.destino / p.arquivo; l.formaInstalada = forma(d);
        try { if (!l.formaInstalada.empty()) { const auto b = binario(d); l.hashInstalado = sha256(b); const auto v = versao(b); l.versaoInstalada = v.texto; l.empresa = v.empresa; l.estranho = !doProjeto(b); } }
        catch (const Erro& e) { l.estranho = true; l.situacao = e.texto; }
        if (auto f = pk.find(maiusculas(p.arquivo)); f != pk.end()) { l.hashPacote = f->second.depois; l.versaoPacote = f->second.versaoDepois; }
        if (!l.situacao.empty()) {}
        else if (l.estranho && !l.formaInstalada.empty()) l.situacao = L"Não é do Prisma: não será tocado";
        else if (l.formaInstalada.empty()) l.situacao = l.hashPacote.empty() ? L"Não instalado" : L"Instalar";
        else if (l.hashPacote.empty()) l.situacao = L"Instalado (fora do pacote)";
        else if (l.hashInstalado == l.hashPacote) l.situacao = L"Atualizado";
        else { const int c = compara(l.versaoPacote, l.versaoInstalada); l.situacao = c > 0 ? L"Atualizar" : c == 0 ? L"Diferente do pacote: reparar" : L"Instalado é mais novo"; }
        r.push_back(l);
    }
    return r;
}
} // namespace manager

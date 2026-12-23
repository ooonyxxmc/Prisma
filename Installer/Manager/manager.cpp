// SPDX-License-Identifier: GPL-3.0-only
// Prisma Manager: instalar, atualizar, reparar, restaurar e desinstalar os Prisma, sem PowerShell. Regras em nucleo.h.
// Janela: PrismaManager.exe [--origem <pasta vst3>] [--destino <pasta>] [--backup <pasta>]
// Linha de comando: PrismaManager.exe --cli atualizar|reparar|inventario|restaurar [lote|ultimo]|remover <arquivo.vst3>...
//                   [--origem P] [--destino D] [--backup B] [--resultado arquivo.txt]
// Abre sem administrador; so pede elevacao (UAC) quando a troca precisa, e ai roda a mesma acao pela linha de comando.
#include "nucleo.h"
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
using namespace manager;

namespace {
Opcoes opcoes;
std::vector<Linha> linhas;
HWND janela, lista, registro, rotulo, bOrigem, bAtualizar, bReparar, bRestaurar, bRemover, bBackup;
HFONT fonte, fonteTitulo;
enum { ID_LISTA = 100, ID_ATUALIZAR, ID_REPARAR, ID_RESTAURAR, ID_REMOVER, ID_BACKUP, ID_ORIGEM };

fs::path pastaDoExe() { wchar_t b[MAX_PATH]; GetModuleFileNameW(nullptr, b, MAX_PATH); return fs::path(b).parent_path(); }
bool elevado() { HANDLE t = nullptr; TOKEN_ELEVATION e{}; DWORD n = 0; bool r = false;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) { r = GetTokenInformation(t, TokenElevation, &e, sizeof e, &n) && e.TokenIsElevated; CloseHandle(t); } return r; }
wstring aspas(const wstring& s) { return L"\"" + s + L"\""; }
wstring juntar(const std::vector<wstring>& l) { wstring s; for (auto& x : l) s += x + L"\r\n"; return s; }
void escreveResultado(const fs::path& f, const Saida& s) { std::ofstream o(f, std::ios::binary); o << s.codigo << "\n" << utf8(juntar(s.linhas)); }
Saida leResultado(const fs::path& f) { Saida s; std::ifstream in(f, std::ios::binary); std::string l; if (std::getline(in, l)) s.codigo = atoi(l.c_str());
    while (std::getline(in, l)) { while (!l.empty() && l.back() == '\r') l.pop_back(); if (!l.empty()) s.linhas.push_back(larga(l)); } return s; }

Saida rodaCli(Acao a, const wstring& alvo, const std::vector<wstring>& arquivos) { return executa(opcoes, a, alvo, arquivos); }

// A mesma acao numa copia elevada deste programa (o Windows mostra o UAC). Espera e le o resultado.
Saida rodaElevado(const wstring& acao, const std::vector<wstring>& extra) {
    wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); const fs::path res = fs::path(t) / (L"prisma-manager-" + std::to_wstring(GetCurrentProcessId()) + L".txt");
    DeleteFileW(res.c_str());
    wstring args = L"--cli " + acao; for (auto& e : extra) args += L" " + aspas(e);
    args += L" --origem " + aspas(opcoes.origem.wstring()) + L" --destino " + aspas(opcoes.destino.wstring()) + L" --backup " + aspas(opcoes.backup.wstring()) + L" --resultado " + aspas(res.wstring());
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    SHELLEXECUTEINFOW si{sizeof si}; si.fMask = SEE_MASK_NOCLOSEPROCESS; si.hwnd = janela; si.lpVerb = L"runas"; si.lpFile = exe; si.lpParameters = args.c_str(); si.nShow = SW_HIDE;
    Saida s;
    if (!ShellExecuteExW(&si) || !si.hProcess) { s.codigo = 5; s.linhas.push_back(L"A permissão de administrador não foi dada. Nada foi trocado."); return s; }
    while (MsgWaitForMultipleObjects(1, &si.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }
    CloseHandle(si.hProcess);
    s = leResultado(res); DeleteFileW(res.c_str());
    if (s.linhas.empty()) { s.codigo = 1; s.linhas.push_back(L"A execução como administrador não devolveu resultado."); }
    return s;
}

void anota(const wstring& s) { const int n = GetWindowTextLengthW(registro); SendMessageW(registro, EM_SETSEL, n, n); SendMessageW(registro, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>((s + L"\r\n").c_str())); }

void atualizaLista() {
    linhas = inventario(opcoes); ListView_DeleteAllItems(lista);
    for (size_t i = 0; i < linhas.size(); ++i) { const auto& l = linhas[i];
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = int(i); it.pszText = const_cast<wchar_t*>(l.p->nome); ListView_InsertItem(lista, &it);
        wstring c1 = l.formaInstalada.empty() ? L"—" : l.versaoInstalada + (l.formaInstalada == L"pasta" ? L" (pasta)" : L""), c2 = l.hashPacote.empty() ? L"—" : l.versaoPacote;
        ListView_SetItemText(lista, int(i), 1, const_cast<wchar_t*>(c1.c_str())); ListView_SetItemText(lista, int(i), 2, const_cast<wchar_t*>(c2.c_str()));
        ListView_SetItemText(lista, int(i), 3, const_cast<wchar_t*>(l.situacao.c_str())); }
    wstring r = L"Pacote: " + (opcoes.origem.empty() || !existe(opcoes.origem / L"SHA256SUMS.txt") ? wstring(L"nenhum (escolha a pasta vst3 do pacote)") : opcoes.origem.wstring()) +
                L"\r\nDestino: " + opcoes.destino.wstring() + L"\r\nBackup: " + opcoes.backup.wstring();
    SetWindowTextW(rotulo, r.c_str());
    const bool pacote = !opcoes.origem.empty() && existe(opcoes.origem / L"SHA256SUMS.txt");
    EnableWindow(bAtualizar, pacote); EnableWindow(bReparar, pacote);
}

void age(Acao a) {
    wstring nomeAcao, alvo; std::vector<wstring> arquivos;
    switch (a) {
    case Acao::Atualizar: nomeAcao = L"atualizar"; break;
    case Acao::Reparar: nomeAcao = L"reparar"; break;
    case Acao::Restaurar: nomeAcao = L"restaurar"; alvo = L"ultimo"; break;
    case Acao::Remover: nomeAcao = L"remover";
        for (int i = -1; (i = ListView_GetNextItem(lista, i, LVNI_SELECTED)) >= 0;) if (!linhas[size_t(i)].formaInstalada.empty() && !linhas[size_t(i)].estranho) arquivos.push_back(linhas[size_t(i)].p->arquivo);
        if (arquivos.empty()) { MessageBoxW(janela, L"Selecione na lista os Prisma instalados que quer desinstalar.", L"Prisma Manager", MB_ICONINFORMATION); return; }
        break;
    }
    // Pergunta com o plano exato antes de mexer
    wstring pergunta;
    try { recupera(opcoes); const auto p = plano(opcoes, a, alvo, arquivos);
        if (p.empty()) { anota(L"Nada a mudar: os arquivos já são estes."); return; }
        for (auto& i : p) pergunta += resumo(i) + L"\n"; }
    catch (const Erro& e) { if (e.codigo != 5) { anota(L"ERRO: " + e.texto); MessageBoxW(janela, e.texto.c_str(), L"Prisma Manager", MB_ICONWARNING); return; } pergunta = L"(o plano será lido como administrador)\n"; }
    pergunta = L"Destino: " + opcoes.destino.wstring() + L"\n\n" + pergunta + L"\nO que sair fica guardado no backup e pode ser restaurado.\nFeche o REAPER e o FL Studio antes. Continuar?";
    if (MessageBoxW(janela, pergunta.c_str(), L"Prisma Manager", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    HCURSOR c = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    Saida s = rodaCli(a, alvo, arquivos);
    if (s.codigo == 5 && !elevado()) { anota(L"Precisa de administrador: pedindo permissão ao Windows."); std::vector<wstring> extra = arquivos; if (!alvo.empty()) extra.insert(extra.begin(), alvo); s = rodaElevado(nomeAcao, extra); }
    SetCursor(c);
    for (auto& l : s.linhas) anota(l);
    if (s.codigo == 4) MessageBoxW(janela, L"Um plugin está em uso. Feche o REAPER e o FL Studio e tente de novo. Nada foi trocado.", L"Prisma Manager", MB_ICONWARNING);
    else if (s.codigo) MessageBoxW(janela, s.linhas.empty() ? L"Erro" : s.linhas.back().c_str(), L"Prisma Manager", MB_ICONWARNING);
    atualizaLista();
}

void escolheOrigem() {
    BROWSEINFOW bi{}; bi.hwndOwner = janela; bi.lpszTitle = L"Pasta vst3 do pacote Prisma (com SHA256SUMS.txt)"; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    if (auto id = SHBrowseForFolderW(&bi)) { wchar_t b[MAX_PATH]; if (SHGetPathFromIDListW(id, b)) { fs::path p = b; if (!existe(p / L"SHA256SUMS.txt") && existe(p / L"vst3" / L"SHA256SUMS.txt")) p /= L"vst3"; opcoes.origem = p; } CoTaskMemFree(id); atualizaLista(); }
}

int dpi = 96; int px(int v) { return MulDiv(v, dpi, 96); }
void posiciona() {
    RECT r; GetClientRect(janela, &r); const int w = r.right, h = r.bottom;
    MoveWindow(rotulo, px(12), px(8), w - px(24), px(54), TRUE);
    MoveWindow(lista, px(12), px(66), w - px(24), px(250), TRUE);
    HWND b[] = {bOrigem, bAtualizar, bReparar, bRestaurar, bRemover, bBackup}; const int bw = (w - px(24) - px(8) * 5) / 6;
    for (int i = 0; i < 6; ++i) MoveWindow(b[i], px(12) + i * (bw + px(8)), px(324), bw, px(32), TRUE);
    MoveWindow(registro, px(12), px(364), w - px(24), h - px(376), TRUE);
    const int cols[4] = {190, 120, 110, 0}; int resto = w - px(24) - px(4); for (int i = 0; i < 3; ++i) { ListView_SetColumnWidth(lista, i, px(cols[i])); resto -= px(cols[i]); } ListView_SetColumnWidth(lista, 3, std::max(px(120), resto - px(20)));
}
void fontes() {
    if (fonte) DeleteObject(fonte); NONCLIENTMETRICSW m{sizeof m}; SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof m, &m, 0, UINT(dpi)); fonte = CreateFontIndirectW(&m.lfMessageFont);
    for (HWND x : {lista, registro, rotulo, bOrigem, bAtualizar, bReparar, bRestaurar, bRemover, bBackup}) SendMessageW(x, WM_SETFONT, WPARAM(fonte), TRUE);
}
LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        janela = w; dpi = int(GetDpiForWindow(w));
        auto botao = [&](const wchar_t* t, int id) { return CreateWindowW(L"BUTTON", t, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 10, 10, w, HMENU(INT_PTR(id)), nullptr, nullptr); };
        rotulo = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 0, 0, 10, 10, w, nullptr, nullptr, nullptr);
        lista = CreateWindowW(WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS, 0, 0, 10, 10, w, HMENU(INT_PTR(ID_LISTA)), nullptr, nullptr);
        ListView_SetExtendedListViewStyle(lista, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        const wchar_t* cols[] = {L"Produto", L"Instalado", L"No pacote", L"Situação"};
        for (int i = 0; i < 4; ++i) { LVCOLUMNW c{}; c.mask = LVCF_TEXT | LVCF_WIDTH; c.cx = 100; c.pszText = const_cast<wchar_t*>(cols[i]); ListView_InsertColumn(lista, i, &c); }
        bOrigem = botao(L"Escolher pacote…", ID_ORIGEM); bAtualizar = botao(L"Instalar / Atualizar", ID_ATUALIZAR); bReparar = botao(L"Reparar", ID_REPARAR);
        bRestaurar = botao(L"Desfazer último", ID_RESTAURAR); bRemover = botao(L"Desinstalar seleção", ID_REMOVER); bBackup = botao(L"Abrir backups", ID_BACKUP);
        registro = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 0, 0, 10, 10, w, nullptr, nullptr, nullptr);
        fontes(); posiciona();
        for (auto& l : recupera(opcoes)) anota(l);
        anota(L"Só os dez Prisma são tocados, e só em " + opcoes.destino.wstring() + L". Cada troca guarda backup conferido por SHA-256.");
        atualizaLista(); return 0; }
    case WM_SIZE: posiciona(); return 0;
    case WM_DPICHANGED: { dpi = HIWORD(wp); const RECT* r = reinterpret_cast<RECT*>(lp); SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER); fontes(); posiciona(); return 0; }
    case WM_GETMINMAXINFO: { auto* i = reinterpret_cast<MINMAXINFO*>(lp); i->ptMinTrackSize = {px(760), px(520)}; return 0; }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_ORIGEM: escolheOrigem(); break;
        case ID_ATUALIZAR: age(Acao::Atualizar); break;
        case ID_REPARAR: age(Acao::Reparar); break;
        case ID_RESTAURAR: age(Acao::Restaurar); break;
        case ID_REMOVER: age(Acao::Remover); break;
        case ID_BACKUP: { std::error_code ec; fs::create_directories(opcoes.backup, ec); ShellExecuteW(w, L"open", opcoes.backup.c_str(), nullptr, nullptr, SW_SHOWNORMAL); break; }
        }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    int argc = 0; wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    opcoes = padrao(); opcoes.origem = pastaDoExe() / L"vst3";
    wstring cli, resultado; std::vector<wstring> resto;
    for (int i = 1; i < argc; ++i) { const wstring a = argv[i];
        if (a == L"--origem" && i + 1 < argc) opcoes.origem = argv[++i];
        else if (a == L"--destino" && i + 1 < argc) opcoes.destino = argv[++i];
        else if (a == L"--backup" && i + 1 < argc) opcoes.backup = argv[++i];
        else if (a == L"--resultado" && i + 1 < argc) resultado = argv[++i];
        else if (a == L"--cli" && i + 1 < argc) cli = argv[++i];
        else resto.push_back(a); }
    if (!cli.empty()) {
        Saida s;
        if (cli == L"inventario") { for (auto& l : inventario(opcoes)) s.linhas.push_back(wstring(l.p->nome) + L"\t" + (l.versaoInstalada.empty() ? L"-" : l.versaoInstalada) + L"\t" + (l.versaoPacote.empty() ? L"-" : l.versaoPacote) + L"\t" + l.situacao); }
        else if (cli == L"atualizar") s = rodaCli(Acao::Atualizar, L"", {});
        else if (cli == L"reparar") s = rodaCli(Acao::Reparar, L"", {});
        else if (cli == L"restaurar") s = rodaCli(Acao::Restaurar, resto.empty() ? L"ultimo" : resto[0], {});
        else if (cli == L"remover") s = rodaCli(Acao::Remover, L"", resto);
        else { s.codigo = 2; s.linhas.push_back(L"acao desconhecida: " + cli); }
        if (!resultado.empty()) escreveResultado(resultado, s);
        if (AttachConsole(ATTACH_PARENT_PROCESS)) { HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE); const std::string t = utf8(juntar(s.linhas)); DWORD n; WriteFile(o, t.data(), DWORD(t.size()), &n, nullptr); }
        LocalFree(argv); return s.codigo;
    }
    LocalFree(argv);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX cc{sizeof cc, ICC_LISTVIEW_CLASSES}; InitCommonControlsEx(&cc); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = inst; c.lpszClassName = L"PrismaManager"; c.hCursor = LoadCursor(nullptr, IDC_ARROW); c.hbrBackground = HBRUSH(COLOR_BTNFACE + 1);
    c.hIcon = LoadIcon(nullptr, IDI_APPLICATION); RegisterClassW(&c);
    const UINT d = GetDpiForSystem();
    HWND w = CreateWindowW(L"PrismaManager", L"Prisma Manager", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, MulDiv(900, int(d), 96), MulDiv(620, int(d), 96), nullptr, nullptr, inst, nullptr);
    ShowWindow(w, show); MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}

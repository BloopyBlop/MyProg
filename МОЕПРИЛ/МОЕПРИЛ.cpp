// temp_email_gui_single_no_expl.cpp
#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <ctime>
#include <fstream>
#include <sstream>
#include <random>

using namespace std;

struct Message {
    string from, to, subject, body;
    time_t timestamp;
};

class TempEmailStore {
public:
    map<string, vector<Message>> inboxes;
    string dbPath = "temp_inboxes_win_single_noex.txt";

    TempEmailStore() { loadDb(); if (inboxes.empty()) { string a = generateAddress(); inboxes[a] = {}; saveDb(); } }

    string randomUsername(size_t len = 6) {
        static const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
        random_device rd; mt19937 gen(rd());
        uniform_int_distribution<size_t> dis(0, sizeof(chars) - 2);
        string s; for (size_t i = 0; i < len; ++i) s += chars[dis(gen)];
        return s;
    }

    string generateAddress() {
        string addr = "user-" + randomUsername() + "@tmp.local";
        if (inboxes.find(addr) == inboxes.end()) inboxes[addr] = {};
        return addr;
    }

    void send(const string& to, const string& sender, const string& subject, const string& body) {
        if (inboxes.find(to) == inboxes.end()) inboxes[to] = {};
        Message m{ sender, to, subject, body, time(nullptr) };
        inboxes[to].push_back(m);
        saveDb();
    }

    vector<Message>& getInbox(const string& addr) { return inboxes[addr]; }
    void clearInbox(const string& addr) { inboxes[addr].clear(); saveDb(); }

    vector<string> listAddresses() const {
        vector<string> v;
        for (auto& p : inboxes) v.push_back(p.first);
        return v;
    }

    void saveDb() {
        ofstream fout(dbPath, ios::trunc);
        if (!fout) return;
        fout << "ADDRS=" << inboxes.size() << "\n";
        for (auto& kv : inboxes) {
            fout << "ADDR=" << kv.first << "\n";
            fout << "COUNT=" << kv.second.size() << "\n";
            for (auto& m : kv.second) {
                fout << "MSG=" << escape(m.from) << "|" << escape(m.to) << "|"
                    << escape(m.subject) << "|" << escape(m.body) << "|" << m.timestamp << "\n";
            }
        }
        fout.close();
    }

    void loadDb() {
        inboxes.clear();
        ifstream fin(dbPath);
        if (!fin) return;
        string line, curAddr;
        while (getline(fin, line)) {
            if (line.rfind("ADDR=", 0) == 0) {
                curAddr = line.substr(5);
                inboxes[curAddr] = {};
            }
            else if (line.rfind("MSG=", 0) == 0) {
                if (curAddr.empty()) continue;
                string payload = line.substr(4);
                vector<string> parts;
                string cur;
                for (char c : payload) {
                    if (c == '|') { parts.push_back(cur); cur.clear(); }
                    else cur += c;
                }
                parts.push_back(cur);
                if (parts.size() >= 5) {
                    Message m{ unescape(parts[0]), unescape(parts[1]),
                               unescape(parts[2]), unescape(parts[3]),
                               (time_t)stoll(parts[4]) };
                    inboxes[curAddr].push_back(m);
                }
            }
        }
        fin.close();
    }

    string escape(const string& s) const {
        string r;
        for (char c : s) {
            if (c == '|' || c == '\\') r += '\\', r += c;
            else if (c == '\n') r += "\\n";
            else r += c;
        }
        return r;
    }
    string unescape(const string& s) const {
        string r; bool esc = false;
        for (char c : s) {
            if (esc) { r += c; esc = false; }
            else if (c == '\\') { esc = true; }
            else r += c;
        }
        return r;
    }
};

// Globals
TempEmailStore g_store;
string g_selectedAddr;
HWND g_hAddrList, g_hTo, g_hFrom, g_hSubject, g_hBody, g_hInbox, g_hStatus;

string fmtTime(time_t t) {
    char buf[64]; struct tm tm;
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    return string(buf);
}

void refreshAddressList() {
    SendMessageA(g_hAddrList, LB_RESETCONTENT, 0, 0);
    auto addrs = g_store.listAddresses();
    for (auto& a : addrs) SendMessageA(g_hAddrList, LB_ADDSTRING, 0, (LPARAM)a.c_str());
    if (!addrs.empty()) {
        SendMessageA(g_hAddrList, LB_SETCURSEL, 0, 0);
        char buf[256];
        GetWindowTextA(g_hAddrList, buf, sizeof(buf));
        g_selectedAddr = buf;
        string text = "(Пусто)";
        auto& msgs = g_store.getInbox(g_selectedAddr);
        if (!msgs.empty()) {
            text.clear();
            for (auto& m : msgs) {
                text += "From: " + m.from + "  |  Subject: " + m.subject + "  |  " + fmtTime(m.timestamp) + "\r\n";
                text += "Body:\r\n" + m.body + "\r\n";
                text += string(60, '-') + "\r\n";
            }
        }
        SetWindowTextA(g_hInbox, text.c_str());
        SetWindowTextA(g_hStatus, ("Выбран адрес: " + g_selectedAddr).c_str());
    }
}

void onCreateAddress() {
    string addr = g_store.generateAddress();
    g_store.saveDb();
    refreshAddressList();
    int n = SendMessageA(g_hAddrList, LB_GETCOUNT, 0, 0);
    if (n > 0) {
        SendMessageA(g_hAddrList, LB_SETCURSEL, n - 1, 0);
        char buf[256]; GetWindowTextA(g_hAddrList, buf, sizeof(buf));
        g_selectedAddr = buf;
        SetWindowTextA(g_hInbox, "(Пусто)");
    }
}

void onSend() {
    char toBuf[512], bodyBuf[4096], subjectBuf[512], fromBuf[512];
    GetWindowTextA(g_hTo, toBuf, sizeof(toBuf));
    GetWindowTextA(g_hBody, bodyBuf, sizeof(bodyBuf));
    GetWindowTextA(g_hSubject, subjectBuf, sizeof(subjectBuf));
    GetWindowTextA(g_hFrom, fromBuf, sizeof(fromBuf));

    string to(toBuf), subject(subjectBuf), body(bodyBuf), sender(fromBuf);
    if (to.empty()) {
        MessageBoxA(NULL, "Укажите поле 'Кому (to)'.", "Ошибка", MB_OK | MB_ICONERROR);
        return;
    }
    g_store.send(to, sender, subject, body);
    g_store.saveDb();
    bool found = false;
    auto list = g_store.listAddresses();
    for (auto& a : list) if (a == to) { found = true; break; }
    if (!found) { g_store.inboxes[to] = {}; refreshAddressList(); }
    SetWindowTextA(g_hTo, "");
    SetWindowTextA(g_hFrom, "");
    SetWindowTextA(g_hSubject, "");
    SetWindowTextA(g_hBody, "");
    if (!g_selectedAddr.empty()) {
        auto& msgs = g_store.getInbox(g_selectedAddr);
        string text;
        if (msgs.empty()) text = "(Пусто)";
        else {
            text.clear();
            for (auto& m : msgs) {
                text += "From: " + m.from + "  |  Subject: " + m.subject +
                    "  |  " + fmtTime(m.timestamp) + "\r\n";
                text += "Body:\r\n" + m.body + "\r\n";
                text += string(60, '-') + "\r\n";
            }
        }
        SetWindowTextA(g_hInbox, text.c_str());
        SetWindowTextA(g_hStatus, ("Сообщение отправлено в " + to).c_str());
    }
}

void onClear() {
    if (g_selectedAddr.empty()) {
        MessageBoxA(NULL, "Выберите адрес в списке.", "Предупреждение", MB_OK | MB_ICONWARNING);
        return;
    }
    g_store.clearInbox(g_selectedAddr);
    g_store.saveDb();
    SetWindowTextA(g_hInbox, "(Пусто)");
    SetWindowTextA(g_hBody, "");
    SetWindowTextA(g_hStatus, ("Ящик очищен: " + g_selectedAddr).c_str());
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        g_hAddrList = CreateWindowA("LISTBOX", "", WS_CHILD | WS_VISIBLE | LBS_STANDARD, 10, 60, 260, 420, hwnd, (HMENU)0, nullptr, nullptr);
        CreateWindowA("STATIC", "Список ящиков", WS_CHILD | WS_VISIBLE, 10, 20, 260, 20, hwnd, nullptr, nullptr, nullptr);

        CreateWindowA("STATIC", "Кому (to):", WS_CHILD | WS_VISIBLE, 280, 60, 90, 20, hwnd, nullptr, nullptr, nullptr);
        g_hTo = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 370, 60, 460, 22, hwnd, nullptr, nullptr, nullptr);

        CreateWindowA("STATIC", "Отправитель (from):", WS_CHILD | WS_VISIBLE, 280, 90, 120, 20, hwnd, nullptr, nullptr, nullptr);
        g_hFrom = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 410, 90, 420, 22, hwnd, nullptr, nullptr, nullptr);

        CreateWindowA("STATIC", "Тема:", WS_CHILD | WS_VISIBLE, 280, 120, 60, 20, hwnd, nullptr, nullptr, nullptr);
        g_hSubject = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 350, 120, 430, 22, hwnd, nullptr, nullptr, nullptr);

        CreateWindowA("STATIC", "Сообщение:", WS_CHILD | WS_VISIBLE, 280, 150, 90, 20, hwnd, nullptr, nullptr, nullptr);
        g_hBody = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL, 370, 150, 470, 120, hwnd, nullptr, nullptr, nullptr);

        CreateWindowA("BUTTON", "Отправить", WS_CHILD | WS_VISIBLE, 770, 280, 110, 30, hwnd, (HMENU)1, nullptr, nullptr);
        CreateWindowA("STATIC", "Входящие:", WS_CHILD | WS_VISIBLE, 370, 290, 540, 20, hwnd, nullptr, nullptr, nullptr);
        g_hInbox = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL, 370, 310, 540, 150, hwnd, nullptr, nullptr, nullptr);

        CreateWindowA("BUTTON", "Создать новый адрес", WS_CHILD | WS_VISIBLE, 10, 10, 180, 28, hwnd, (HMENU)2, nullptr, nullptr);
        CreateWindowA("BUTTON", "Очистить выбранный ящик", WS_CHILD | WS_VISIBLE, 720, 520, 180, 28, hwnd, (HMENU)3, nullptr, nullptr);

        g_hStatus = CreateWindowA("STATIC", "Статус", WS_CHILD | WS_VISIBLE, 10, 500, 700, 20, hwnd, nullptr, nullptr, nullptr);
        refreshAddressList();
        break;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == 1) onSend();
        else if (id == 2) onCreateAddress();
        else if (id == 3) onClear();
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    const wchar_t CLASS_NAME[] = L"TempMailWin32SingleNoEx";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    if (!RegisterClass(&wc)) return 1;

    HWND hwnd = CreateWindowEx(0, CLASS_NAME, L"TempMail GUI — простое временное почтовое ящикa",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 900, 600, nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) return 2;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessage(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}
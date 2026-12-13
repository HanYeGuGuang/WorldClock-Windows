/* 世界时钟 for Windows 7+ —— 纯 Win32,无运行库依赖。
   NTP 校时(UDP 123)+ 注册表时区数据(含夏令时)。 */
#include "win.h"
#include "core.h"

/* ---- 不使用 C 运行库,自备编译器可能生成调用的函数 ---- */
__attribute__((optnone, noinline)) void* memset(void* d, int c, __SIZE_TYPE__ n) {
    BYTE* p = (BYTE*)d; while (n--) *p++ = (BYTE)c; return d;
}
__attribute__((optnone, noinline)) void* memcpy(void* d, const void* s, __SIZE_TYPE__ n) {
    BYTE* p = (BYTE*)d; const BYTE* q = (const BYTE*)s; while (n--) *p++ = *q++; return d;
}

/* ---------- 版本 / 更新地址 ---------- */
#define APP_VERSION "2.1"
#define APP_VERSION_W L"2.1"
/* 更新地址槽:未配置时保持占位符;set_update_url.py 可直接改写已编译的 exe 里的这个槽。volatile 防止被编译器折叠。 */
static volatile char UPDATE_SLOT[264] = "WCUPDSLThttps://api.github.com/repos/HanYeGuGuang/WorldClock-Windows/releases/latest";   /* 前 8 字节是定位标识,URL 从第 9 字节起,最长 247 */

/* ---------- 数据 ---------- */
typedef struct { LPCWSTR name; const char* host; } Server;
static const Server SERVERS[] = {
    {L"中国 · 阿里云", "ntp.aliyun.com"},
    {L"中国 · 国家授时中心", "ntp.ntsc.ac.cn"},
    {L"中国 · NTP 池", "cn.pool.ntp.org"},
    {L"中国香港 · NTP 池", "hk.pool.ntp.org"},
    {L"中国台湾 · NTP 池", "tw.pool.ntp.org"},
    {L"日本 · NICT", "ntp.nict.jp"},
    {L"韩国 · NTP 池", "kr.pool.ntp.org"},
    {L"新加坡 · NTP 池", "sg.pool.ntp.org"},
    {L"印度 · NTP 池", "in.pool.ntp.org"},
    {L"俄罗斯 · NTP 池", "ru.pool.ntp.org"},
    {L"德国 · PTB", "ptbtime1.ptb.de"},
    {L"英国 · NTP 池", "uk.pool.ntp.org"},
    {L"法国 · NTP 池", "fr.pool.ntp.org"},
    {L"美国 · NIST", "time.nist.gov"},
    {L"美国 · Google", "time.google.com"},
    {L"美国 · Apple", "time.apple.com"},
    {L"美国 · Cloudflare", "time.cloudflare.com"},
    {L"美国 · 微软 Windows", "time.windows.com"},
    {L"加拿大 · NTP 池", "ca.pool.ntp.org"},
    {L"澳大利亚 · NTP 池", "au.pool.ntp.org"},
    {L"新西兰 · NTP 池", "nz.pool.ntp.org"},
    {L"巴西 · NTP 池", "br.pool.ntp.org"},
    {L"南非 · NTP 池", "za.pool.ntp.org"},
    {L"全球 · NTP 池", "pool.ntp.org"},
};
#define NSERVERS ((int)(sizeof(SERVERS) / sizeof(SERVERS[0])))
/* “自动”模式依次尝试的服务器下标 */
static const int AUTO_ORDER[] = {0, 1, 17, 16, 14, 23};
#define NAUTO ((int)(sizeof(AUTO_ORDER) / sizeof(AUTO_ORDER[0])))

typedef struct { LPCWSTR name; LPCWSTR key; } City;   /* key = Windows 时区注册表键名(各语言系统通用) */
static const City CITIES[] = {
    {L"北京", L"China Standard Time"},
    {L"东京", L"Tokyo Standard Time"},
    {L"首尔", L"Korea Standard Time"},
    {L"新加坡", L"Singapore Standard Time"},
    {L"曼谷", L"SE Asia Standard Time"},
    {L"新德里", L"India Standard Time"},
    {L"迪拜", L"Arabian Standard Time"},
    {L"莫斯科", L"Russian Standard Time"},
    {L"伊斯坦布尔", L"Turkey Standard Time"},
    {L"开罗", L"Egypt Standard Time"},
    {L"约翰内斯堡", L"South Africa Standard Time"},
    {L"伦敦", L"GMT Standard Time"},
    {L"巴黎", L"Romance Standard Time"},
    {L"柏林", L"W. Europe Standard Time"},
    {L"纽约", L"Eastern Standard Time"},
    {L"芝加哥", L"Central Standard Time"},
    {L"丹佛", L"Mountain Standard Time"},
    {L"洛杉矶", L"Pacific Standard Time"},
    {L"檀香山", L"Hawaiian Standard Time"},
    {L"圣保罗", L"E. South America Standard Time"},
    {L"悉尼", L"AUS Eastern Standard Time"},
    {L"奥克兰", L"New Zealand Standard Time"},
    {L"协调世界时 UTC", L"UTC"},
};
#define NCITIES ((int)(sizeof(CITIES) / sizeof(CITIES[0])))

/* ---------- 全局状态 ---------- */
static TIME_ZONE_INFORMATION g_tz[NCITIES];
static BYTE g_tzok[NCITIES];
static HWND g_hwnd, g_combo, g_btn, g_btn2;
static HFONT fBig, fMid, fName, fSmall, fRow, fUI;
static HBRUSH bBg, bCard, bLine;
static HPEN pCard;
static int g_dpi = 96, g_cw = 520, g_ch = 780, g_scroll = 0, g_sel = 0, g_lastsec = -1;
static i64 g_offset = 0;           /* 100ns:NTP 时间 - 本机时间 */
static volatile int g_syncing = 0;
static int g_synced = 0;
static WCHAR g_status[256] = L"正在同步…";
static int g_statusOk = 0;

/* 同步线程 -> UI 线程的结果 */
static struct { int ok; i64 offset, delay; int server; } g_res;

#define WM_SYNCDONE (WM_APP + 1)
#define WM_UPDATEDONE (WM_APP + 2)
#define ID_COMBO 101
#define ID_SYNC 102
#define ID_UPDATE 103
#define TIMER_TICK 1
#define TIMER_SYNC 2

#define COL_BG    RGB(243, 245, 249)
#define COL_CARD  RGB(255, 255, 255)
#define COL_LINE  RGB(222, 227, 235)
#define COL_TEXT  RGB(20, 24, 31)
#define COL_MUTE  RGB(102, 112, 133)
#define COL_OK    RGB(24, 138, 91)
#define COL_BAD   RGB(192, 53, 61)

static int sc(int v) { return (v * g_dpi + 48) / 96; }

/* ---------- 小工具 ---------- */
static u64 now_ticks(void) {
    FILETIME f; GetSystemTimeAsFileTime(&f);
    return ((u64)f.hi << 32) | f.lo;
}
static void ticks_to_st(u64 t, SYSTEMTIME* st) {
    FILETIME f; f.lo = (DWORD)t; f.hi = (DWORD)(t >> 32);
    FileTimeToSystemTime(&f, st);
}
static u64 st_to_ticks(const SYSTEMTIME* st) {
    FILETIME f; SystemTimeToFileTime(st, &f);
    return ((u64)f.hi << 32) | f.lo;
}
static int wcat(WCHAR* d, int pos, LPCWSTR s) { while (*s) d[pos++] = *s++; d[pos] = 0; return pos; }
static const WCHAR* WEEK[] = {L"日", L"一", L"二", L"三", L"四", L"五", L"六"};

/* 从注册表读取 Windows 时区(含夏令时规则) */
static int load_tz(LPCWSTR key, TIME_ZONE_INFORMATION* tz) {
    memset(tz, 0, sizeof(*tz));
    if (key[0] == 'U' && key[1] == 'T' && key[2] == 'C' && key[3] == 0) return 1;
    WCHAR path[200];
    int p = wcat(path, 0, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Time Zones\\");
    wcat(path, p, key);
    HKEY h;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_WOW64_64KEY, &h) != 0) return 0;
    TZI_REG t; DWORD sz = sizeof(t), type = 0;
    LONG r = RegQueryValueExW(h, L"TZI", 0, &type, (BYTE*)&t, &sz);
    RegCloseKey(h);
    if (r != 0 || sz != sizeof(t)) return 0;
    tz->Bias = t.Bias; tz->StandardBias = t.StandardBias; tz->DaylightBias = t.DaylightBias;
    tz->StandardDate = t.StandardDate; tz->DaylightDate = t.DaylightDate;
    return 1;
}

static int reg_load_server(void) {
    HKEY h; DWORD v = 0, sz = 4, type = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\WorldClockApp", 0, KEY_READ, &h) == 0) {
        if (RegQueryValueExW(h, L"Server", 0, &type, (BYTE*)&v, &sz) != 0 || type != REG_DWORD) v = 0;
        RegCloseKey(h);
    }
    return (int)(v > (DWORD)NSERVERS ? 0 : v);
}
static void reg_save_server(int v) {
    HKEY h; DWORD d = (DWORD)v;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\WorldClockApp", 0, NULL, 0, KEY_WRITE, NULL, &h, NULL) == 0) {
        RegSetValueExW(h, L"Server", 0, REG_DWORD, (const BYTE*)&d, 4);
        RegCloseKey(h);
    }
}

/* ---------- NTP ---------- */
static int ntp_query(const char* host, int timeoutMs, i64* off, i64* delay) {
    HOSTENT* he = gethostbyname(host);
    if (!he || he->h_addrtype != 2 || he->h_length != 4 || !he->h_addr_list || !he->h_addr_list[0]) return 0;
    SOCKET s = socket(2, 2, 17);                     /* AF_INET, SOCK_DGRAM, UDP */
    if (s == (SOCKET)-1) return 0;
    DWORD to = (DWORD)timeoutMs;
    setsockopt(s, 0xffff, 0x1006, (const char*)&to, 4);   /* SOL_SOCKET, SO_RCVTIMEO */
    SOCKADDR_IN sa; memset(&sa, 0, sizeof(sa));
    sa.sin_family = 2; sa.sin_port = 0x7B00;               /* 端口 123(网络字节序) */
    memcpy(&sa.sin_addr, he->h_addr_list[0], 4);
    BYTE req[48], resp[128];
    memset(req, 0, sizeof(req)); req[0] = 0x1B;            /* LI=0 VN=3 Mode=3 */
    int ok = 0;
    u64 t0 = now_ticks();
    if (sendto(s, (const char*)req, 48, 0, &sa, (int)sizeof(sa)) == 48) {
        int n = recvfrom(s, (char*)resp, (int)sizeof(resp), 0, NULL, NULL);
        u64 t3 = now_ticks();
        if (n >= 48) ok = ntp_compute(resp, n, t0, t3, off, delay);
    }
    closesocket(s);
    return ok;
}

static DWORD __stdcall SyncThread(PVOID arg) {
    int sel = (int)(__INTPTR_TYPE__)arg;
    i64 off = 0, dl = 0; int ok = 0, used = -1;
    if (sel == 0) {
        for (int i = 0; i < NAUTO && !ok; i++) {
            ok = ntp_query(SERVERS[AUTO_ORDER[i]].host, 2500, &off, &dl);
            if (ok) used = AUTO_ORDER[i];
        }
    } else {
        ok = ntp_query(SERVERS[sel - 1].host, 5000, &off, &dl);
        if (ok) used = sel - 1;
    }
    g_res.ok = ok; g_res.offset = off; g_res.delay = dl; g_res.server = used;
    PostMessageW(g_hwnd, WM_SYNCDONE, 0, 0);
    return 0;
}

static void start_sync(void) {
    if (g_syncing) return;
    g_syncing = 1;
    wcat(g_status, 0, L"正在同步…");
    g_statusOk = 0;
    HANDLE t = CreateThread(NULL, 0, SyncThread, (PVOID)(__INTPTR_TYPE__)g_sel, 0, NULL);
    if (t) CloseHandle(t); else g_syncing = 0;
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void on_sync_done(void) {
    g_syncing = 0;
    if (g_res.ok) {
        g_offset = g_res.offset; g_synced = 1;
        SYSTEMTIME st; ticks_to_st(now_ticks() + (u64)g_offset, &st);
        SYSTEMTIME lt; SystemTimeToTzSpecificLocalTime(NULL, &st, &lt);
        i64 ms = ticks_to_ms(g_offset);
        wsprintfW(g_status, L"已同步:%s\n设备时钟偏差 %c%d ms · 延迟 %d ms · 更新于 %02d:%02d:%02d(每 10 分钟自动更新)",
                  SERVERS[g_res.server].name, ms < 0 ? '-' : '+', (int)(ms < 0 ? -ms : ms),
                  (int)ticks_to_ms(g_res.delay), lt.wHour, lt.wMinute, lt.wSecond);
        g_statusOk = 1;
    } else if (g_synced) {
        wcat(g_status, 0, L"同步失败(网络或服务器不可用),沿用上次校准结果");
        g_statusOk = 2;
    } else {
        wcat(g_status, 0, L"同步失败(未联网或 UDP 123 端口被拦截),当前使用本机系统时间");
        g_statusOk = 2;
    }
    InvalidateRect(g_hwnd, NULL, FALSE);
}

/* ---------- 检查更新(WinHTTP) ---------- */
enum { UPD_NONE = 0, UPD_NEWER, UPD_LATEST, UPD_ERROR, UPD_UNSET };
static struct { int state, silent; char version[48], url[400], notes[512]; } g_upd;
static volatile int g_updbusy = 0;

static int starts(const char* s, const char* p) { while (*p) if (*s++ != *p++) return 0; return 1; }

/* 仅支持 http/https;主机和路径只允许可打印 ASCII(无空格) */
static int http_get(const char* url, char* body, int cap) {
    int secure = 1; DWORD port = 443;
    if (starts(url, "https://")) url += 8;
    else if (starts(url, "http://")) { url += 7; secure = 0; port = 80; }
    else return 0;
    WCHAR host[128], path[512]; int hn = 0, pn = 0;
    while (*url && *url != '/' && *url != ':') { if (hn >= 127 || (BYTE)*url <= 32 || (BYTE)*url > 126) return 0; host[hn++] = (WCHAR)*url++; }
    host[hn] = 0; if (!hn) return 0;
    if (*url == ':') { url++; port = 0; while (*url >= '0' && *url <= '9') port = port * 10 + (DWORD)(*url++ - '0'); if (!port || port > 65535) return 0; }
    if (!*url) path[pn++] = '/';
    while (*url) { if (pn >= 511 || (BYTE)*url <= 32 || (BYTE)*url > 126) return 0; path[pn++] = (WCHAR)*url++; }
    path[pn] = 0;

    int ok = 0, n = 0;
    HANDLE s = WinHttpOpen(L"WorldClock/" APP_VERSION_W, 0 /*默认代理*/, NULL, NULL, 0), c = NULL, r = NULL;
    if (!s) return 0;
    WinHttpSetTimeouts(s, 5000, 5000, 6000, 6000);
    if (secure) { DWORD protos = 0xA80; WinHttpSetOption(s, 84 /*SECURE_PROTOCOLS*/, &protos, 4); }  /* 启用 TLS 1.0/1.1/1.2;Win7 需已装 TLS1.2 更新 */
    c = WinHttpConnect(s, host, port, 0);
    if (c) r = WinHttpOpenRequest(c, L"GET", path, NULL, NULL, NULL, secure ? 0x00800000 : 0);
    if (r && WinHttpSendRequest(r, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL)) {
        DWORD code = 0, sz = 4;
        if (WinHttpQueryHeaders(r, 19 | 0x20000000 /*STATUS_CODE|NUMBER*/, NULL, &code, &sz, NULL) && code == 200) {
            DWORD got = 0;
            while (n < cap - 1 && WinHttpReadData(r, body + n, (DWORD)(cap - 1 - n), &got) && got > 0) n += (int)got;
            body[n] = 0; ok = n > 0;
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return ok;
}

static DWORD __stdcall UpdateThread(PVOID arg) {
    static char body[131072]; (void)arg;          /* GitHub 发布信息含资源列表,可能有十几 KB */
    g_upd.version[0] = g_upd.url[0] = g_upd.notes[0] = 0;
    char url[256]; int i = 0;
    for (; i < 247 && UPDATE_SLOT[8 + i]; i++) url[i] = UPDATE_SLOT[8 + i];
    url[i] = 0;
    if (!starts(url, "https://") && !starts(url, "http://")) g_upd.state = UPD_UNSET;
    else if (!http_get(url, body, sizeof(body)) || !json_complete(body) || (!json_str(body, "version", g_upd.version, sizeof(g_upd.version)) && !json_str(body, "tag_name", g_upd.version, sizeof(g_upd.version))))
        g_upd.state = UPD_ERROR;
    else {
        if (!json_str(body, "windows", g_upd.url, sizeof(g_upd.url)) && !json_str(body, "html_url", g_upd.url, sizeof(g_upd.url)))
            json_str(body, "url", g_upd.url, sizeof(g_upd.url));      /* 先 GitHub 发布页 html_url;其次自建 version.json 的 url(GitHub 的 url 字段是接口地址,不能用) */
        if (!json_str(body, "notes", g_upd.notes, sizeof(g_upd.notes))) json_str(body, "body", g_upd.notes, sizeof(g_upd.notes));
        g_upd.state = ver_newer(g_upd.version, APP_VERSION) ? UPD_NEWER : UPD_LATEST;
    }
    g_updbusy = 0;
    PostMessageW(g_hwnd, WM_UPDATEDONE, 0, 0);
    return 0;
}

/* silent=1:启动时自动检查,只有发现新版本才弹窗;silent=0:手动检查,任何结果都提示 */
static void start_update_check(int silent) {
    if (g_updbusy) return;
    g_updbusy = 1; g_upd.silent = silent; g_upd.state = UPD_NONE;
    HANDLE t = CreateThread(NULL, 0, UpdateThread, NULL, 0, NULL);
    if (t) CloseHandle(t); else g_updbusy = 0;
}

static void on_update_done(void) {
    static WCHAR msg[1400], tmp[600];            /* 静态:避免大栈帧触发 __chkstk(无运行库);仅界面线程使用 */
    int p = 0;
    if (g_upd.state == UPD_NEWER) {
        p = wcat(msg, 0, L"发现新版本 v");
        for (const char* q = ver_show(g_upd.version); *q && p < 100; q++) { msg[p++] = (WCHAR)(BYTE)*q; } msg[p] = 0;
        p = wcat(msg, p, L"(当前 v" APP_VERSION_W L")\n\n");
        if (g_upd.notes[0] && MultiByteToWideChar(CP_UTF8, 0, g_upd.notes, -1, tmp, 600) > 0) { p = wcat(msg, p, tmp); p = wcat(msg, p, L"\n\n"); }
        p = wcat(msg, p, L"是否现在前往下载?");
        if (MessageBoxW(g_hwnd, msg, L"世界时钟 · 检查更新", MB_YESNO | MB_ICONQUESTION) == IDYES &&
            (starts(g_upd.url, "https://") || starts(g_upd.url, "http://")) &&
            MultiByteToWideChar(CP_UTF8, 0, g_upd.url, -1, tmp, 600) > 0)
            ShellExecuteW(NULL, L"open", tmp, NULL, NULL, SW_SHOW);
        return;
    }
    if (g_upd.silent) return;
    if (g_upd.state == UPD_LATEST) MessageBoxW(g_hwnd, L"已是最新版本 v" APP_VERSION_W, L"世界时钟 · 检查更新", MB_ICONINFORMATION);
    else if (g_upd.state == UPD_UNSET) MessageBoxW(g_hwnd, L"尚未配置更新地址。\n请用 set_update_url.py 写入你的 version.json 地址。", L"世界时钟 · 检查更新", MB_ICONINFORMATION);
    else MessageBoxW(g_hwnd, L"检查更新失败(未联网,或更新地址不可用)。", L"世界时钟 · 检查更新", MB_ICONINFORMATION);
}

/* ---------- 布局 / 绘制 ---------- */
static int hdr_h(void) { return sc(196); }
static int row_pitch(void) { return sc(64); }
static int content_h(void) { return NCITIES * row_pitch() + sc(8); }

static void update_scroll(void) {
    int view = g_ch - hdr_h(); if (view < 1) view = 1;
    int maxpos = content_h() - view; if (maxpos < 0) maxpos = 0;
    if (g_scroll > maxpos) g_scroll = maxpos;
    if (g_scroll < 0) g_scroll = 0;
    SCROLLINFO si; memset(&si, 0, sizeof(si));
    si.cbSize = sizeof(si); si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0; si.nMax = content_h() - 1; si.nPage = (UINT)view; si.nPos = g_scroll;
    SetScrollInfo(g_hwnd, SB_VERT, &si, TRUE);
}
static void scroll_to(int pos) { g_scroll = pos; update_scroll(); InvalidateRect(g_hwnd, NULL, FALSE); }

static void layout(void) {
    if (!g_combo) return;
    int btnw = sc(88), gap = sc(8), m = sc(16);
    int cw = g_cw - 2 * m - 2 * btnw - 2 * gap; if (cw < sc(100)) cw = sc(100);
    MoveWindow(g_combo, m, sc(114), cw, sc(300), TRUE);
    MoveWindow(g_btn, m + cw + gap, sc(113), btnw, sc(28), TRUE);
    MoveWindow(g_btn2, m + cw + gap + btnw + gap, sc(113), btnw, sc(28), TRUE);
}

static void text(HDC dc, HFONT f, COLORREF c, LPCWSTR s, int l, int t, int r, int b, UINT fl) {
    RECT rc = {l, t, r, b};
    SelectObject(dc, f); SetTextColor(dc, c);
    DrawTextW(dc, s, -1, &rc, fl | DT_NOPREFIX);
}

static void paint(HDC wdc) {
    HDC dc = CreateCompatibleDC(wdc);
    HBITMAP bmp = CreateCompatibleBitmap(wdc, g_cw, g_ch);
    HGDIOBJ oldBmp = SelectObject(dc, bmp);
    RECT all = {0, 0, g_cw, g_ch};
    FillRect(dc, &all, bBg);
    SetBkMode(dc, TRANSPARENT);

    SYSTEMTIME utc; u64 now = now_ticks() + (u64)g_offset;
    ticks_to_st(now, &utc);
    int H = hdr_h(), m = sc(16);

    /* 城市行(先画,再用页眉盖住滚出顶部的部分) */
    SelectObject(dc, pCard);
    SelectObject(dc, bCard);
    for (int i = 0; i < NCITIES; i++) {
        int top = H + sc(4) + i * row_pitch() - g_scroll, bot = top + sc(56);
        if (bot < H || top > g_ch) continue;
        WCHAR a[64], b[96];
        if (!g_tzok[i]) {
            RoundRect(dc, m, top, g_cw - m, bot, sc(12), sc(12));
            text(dc, fName, COL_TEXT, CITIES[i].name, m + sc(16), top, g_cw / 2, bot, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            text(dc, fSmall, COL_MUTE, L"本机无此时区数据", g_cw / 2, top, g_cw - m - sc(16), bot, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            continue;
        }
        SYSTEMTIME lt; SystemTimeToTzSpecificLocalTime(&g_tz[i], &utc, &lt);
        i64 diff = (i64)(st_to_ticks(&lt) - st_to_ticks(&utc));
        int mins = (int)udiv64((u64)(diff < 0 ? -diff : diff), 600000000ULL);
        wsprintfW(a, L"%02d:%02d:%02d", lt.wHour, lt.wMinute, lt.wSecond);
        wsprintfW(b, L"%d月%d日 周%s   UTC%c%02d:%02d", lt.wMonth, lt.wDay, WEEK[lt.wDayOfWeek % 7],
                  diff < 0 ? '-' : '+', mins / 60, mins % 60);
        RoundRect(dc, m, top, g_cw - m, bot, sc(12), sc(12));
        text(dc, fName, COL_TEXT, CITIES[i].name, m + sc(16), top + sc(6), g_cw * 6 / 10, top + sc(32), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        text(dc, fSmall, COL_MUTE, b, m + sc(16), top + sc(32), g_cw - m - sc(16), bot, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        text(dc, fRow, COL_TEXT, a, g_cw / 2, top, g_cw - m - sc(16), bot, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    /* 页眉 */
    RECT hr = {0, 0, g_cw, H};
    FillRect(dc, &hr, bBg);
    RECT line = {0, H - 1, g_cw, H};
    FillRect(dc, &line, bLine);
    SYSTEMTIME lt; SystemTimeToTzSpecificLocalTime(NULL, &utc, &lt);
    TIME_ZONE_INFORMATION cur; DWORD r = GetTimeZoneInformation(&cur);
    WCHAR big[32], date[128];
    wsprintfW(big, L"%02d:%02d:%02d", lt.wHour, lt.wMinute, lt.wSecond);
    wsprintfW(date, L"%d年%d月%d日 星期%s   %s", lt.wYear, lt.wMonth, lt.wDay, WEEK[lt.wDayOfWeek % 7],
              r == 2 ? cur.DaylightName : cur.StandardName);
    text(dc, fSmall, COL_MUTE, L"本机当前时间", m, sc(8), g_cw - m, sc(26), DT_LEFT | DT_SINGLELINE);
    text(dc, fSmall, COL_MUTE, L"v" APP_VERSION_W, m, sc(8), g_cw - m, sc(26), DT_RIGHT | DT_SINGLELINE);
    text(dc, fBig, COL_TEXT, big, m, sc(26), g_cw - m, sc(88), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    text(dc, fMid, COL_MUTE, date, m, sc(88), g_cw - m, sc(112), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    text(dc, fSmall, g_statusOk == 1 ? COL_OK : (g_statusOk == 2 ? COL_BAD : COL_MUTE), g_status,
         m, sc(150), g_cw - m, H - sc(4), DT_LEFT | DT_WORDBREAK);

    BitBlt(wdc, 0, 0, g_cw, g_ch, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
}

static void make_children(HWND hwnd) {
    HINSTANCE hi = GetModuleHandleW(NULL);
    g_combo = CreateWindowExW(0, L"COMBOBOX", NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                              0, 0, 100, 100, hwnd, (HMENU)(__INTPTR_TYPE__)ID_COMBO, hi, NULL);
    g_btn = CreateWindowExW(0, L"BUTTON", L"立即同步", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                            0, 0, 100, 28, hwnd, (HMENU)(__INTPTR_TYPE__)ID_SYNC, hi, NULL);
    g_btn2 = CreateWindowExW(0, L"BUTTON", L"检查更新", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                             0, 0, 100, 28, hwnd, (HMENU)(__INTPTR_TYPE__)ID_UPDATE, hi, NULL);
    SendMessageW(g_btn2, WM_SETFONT, (WPARAM)fUI, TRUE);
    SendMessageW(g_combo, WM_SETFONT, (WPARAM)fUI, TRUE);
    SendMessageW(g_btn, WM_SETFONT, (WPARAM)fUI, TRUE);
    SendMessageW(g_combo, CB_ADDSTRING, 0, (LPARAM)L"自动(依次尝试常用服务器)");
    for (int i = 0; i < NSERVERS; i++) {
        WCHAR buf[128]; int ln = wcat(buf, 0, SERVERS[i].name);
        ln = wcat(buf, ln, L"   ");
        for (const char* p = SERVERS[i].host; *p; p++) buf[ln++] = (WCHAR)*p;
        buf[ln] = 0;
        SendMessageW(g_combo, CB_ADDSTRING, 0, (LPARAM)buf);
    }
    SendMessageW(g_combo, CB_SETCURSEL, (WPARAM)g_sel, 0);
}

static LRESULT __stdcall WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_hwnd = hwnd;
        make_children(hwnd);
        return 0;
    case WM_SIZE:
        if (wp != 1) {
            g_cw = LOWORD(lp); g_ch = HIWORD(lp);
            if (g_cw < 1) g_cw = 1;
            if (g_ch < 1) g_ch = 1;
            layout(); update_scroll();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = (MINMAXINFO*)lp;
        mm->ptMinTrackSize.x = sc(420); mm->ptMinTrackSize.y = sc(420);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        paint(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_TIMER:
        if (wp == TIMER_TICK) {
            SYSTEMTIME st; ticks_to_st(now_ticks() + (u64)g_offset, &st);
            int key = st.wSecond + 60 * st.wMinute;
            if (key != g_lastsec) { g_lastsec = key; InvalidateRect(hwnd, NULL, FALSE); }
        } else if (wp == TIMER_SYNC) {
            start_sync();
        }
        return 0;
    case WM_VSCROLL: {
        SCROLLINFO si; memset(&si, 0, sizeof(si));
        si.cbSize = sizeof(si); si.fMask = SIF_ALL;
        GetScrollInfo(hwnd, SB_VERT, &si);
        int pos = si.nPos;
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= row_pitch() / 2; break;
        case SB_LINEDOWN: pos += row_pitch() / 2; break;
        case SB_PAGEUP: pos -= (int)si.nPage; break;
        case SB_PAGEDOWN: pos += (int)si.nPage; break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        default: return 0;
        }
        scroll_to(pos);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int delta = (short)HIWORD(wp);
        scroll_to(g_scroll - delta * row_pitch() / 120);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == ID_UPDATE && HIWORD(wp) == BN_CLICKED) {
            start_update_check(0);
        } else if (LOWORD(wp) == ID_SYNC && HIWORD(wp) == BN_CLICKED) {
            start_sync();
        } else if (LOWORD(wp) == ID_COMBO && HIWORD(wp) == CBN_SELCHANGE) {
            int s = (int)SendMessageW(g_combo, CB_GETCURSEL, 0, 0);
            if (s >= 0 && s != g_sel) { g_sel = s; reg_save_server(s); start_sync(); }
        }
        return 0;
    case WM_SYNCDONE:
        on_sync_done();
        return 0;
    case WM_UPDATEDONE:
        on_update_done();
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static HFONT mkfont(int px, int weight, LPCWSTR face) {
    return CreateFontW(-sc(px), 0, 0, 0, weight, 0, 0, 0, 1 /*DEFAULT_CHARSET*/, 0, 0, 5 /*CLEARTYPE*/, 0, face);
}

void WinMainCRTStartup(void) {
    HINSTANCE hi = GetModuleHandleW(NULL);
    SetProcessDPIAware();
    InitCommonControls();
    BYTE wsa[512]; WSAStartup(0x0202, wsa);

    HDC sdc = GetDC(NULL);
    g_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(NULL, sdc);
    if (g_dpi < 96) g_dpi = 96;

    for (int i = 0; i < NCITIES; i++) g_tzok[i] = (BYTE)load_tz(CITIES[i].key, &g_tz[i]);
    g_sel = reg_load_server();

    fBig = mkfont(48, 700, L"Consolas");
    fMid = mkfont(15, 400, L"Microsoft YaHei UI");
    fName = mkfont(18, 400, L"Microsoft YaHei UI");
    fSmall = mkfont(13, 400, L"Microsoft YaHei UI");
    fRow = mkfont(26, 700, L"Consolas");
    fUI = mkfont(14, 400, L"Microsoft YaHei UI");
    bBg = CreateSolidBrush(COL_BG); bCard = CreateSolidBrush(COL_CARD); bLine = CreateSolidBrush(COL_LINE);
    pCard = CreatePen(0, 1, COL_LINE);

    WNDCLASSEXW wc; memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW; wc.lpfnWndProc = WndProc; wc.hInstance = hi;
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(IDC_ARROW));
    wc.lpszClassName = L"WorldClockWnd";
    RegisterClassExW(&wc);

    HWND w = CreateWindowExW(0, L"WorldClockWnd", L"世界时钟", WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, sc(540), sc(800), NULL, NULL, hi, NULL);
    if (!w) ExitProcess(1);
    ShowWindow(w, SW_SHOW);
    UpdateWindow(w);
    SetTimer(w, TIMER_TICK, 100, NULL);
    SetTimer(w, TIMER_SYNC, 600000, NULL);
    start_sync();
    start_update_check(1);                 /* 每次打开自动静默检查更新 */

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ExitProcess((UINT)m.wParam);
}

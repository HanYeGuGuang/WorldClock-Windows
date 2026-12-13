/* 与平台无关的核心逻辑:64 位除法、NTP 报文解析。不依赖任何头文件/运行库。 */
#ifndef CORE_H
#define CORE_H
typedef unsigned char u8;
typedef unsigned int u32;
typedef int i32;
typedef unsigned long long u64;
typedef long long i64;

/* 二进制长除法:避免 32 位目标需要 __aulldiv 等编译器运行库函数 */
static u64 udiv64(u64 n, u64 d) {
    u64 q = 0, r = 0;
    for (int i = 0; i < 64; i++) {
        r = (r << 1) | (n >> 63);
        n <<= 1;
        q <<= 1;
        if (r >= d) { r -= d; q |= 1; }
    }
    return q;
}

/* 有符号 100ns -> 毫秒(向零取整) */
static i64 ticks_to_ms(i64 t) {
    if (t < 0) return -(i64)udiv64((u64)(-t), 10000);
    return (i64)udiv64((u64)t, 10000);
}

static u32 be32(const u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | (u32)p[3];
}

/* NTP 时间戳(1900 起的秒 + 2^-32 小数) -> FILETIME(1601 起的 100ns) */
static u64 ntp_to_ticks(u32 sec, u32 frac) {
    if (sec == 0 && frac == 0) return 0;
    u64 s = sec;
    if (!(sec & 0x80000000u)) s += 4294967296ULL;   /* 2036 年之后的新纪元 */
    return (s + 9435484800ULL) * 10000000ULL + (((u64)frac * 10000000ULL) >> 32);
}

/* t0/t3:本机发送/接收时刻;应答中 t1=服务器接收、t2=服务器发送。成功返回 1。 */
static int ntp_compute(const u8* b, int len, u64 t0, u64 t3, i64* offset, i64* delay) {
    if (len < 48) return 0;
    int mode = b[0] & 7;
    if (mode != 4 && mode != 5) return 0;     /* 必须是服务器应答 */
    if ((b[0] >> 6) == 3) return 0;           /* 服务器未同步 */
    if (b[1] == 0) return 0;                  /* Kiss-o'-Death */
    u64 t1 = ntp_to_ticks(be32(b + 32), be32(b + 36));
    u64 t2 = ntp_to_ticks(be32(b + 40), be32(b + 44));
    if (t2 == 0) return 0;
    *offset = (((i64)(t1 - t0)) + ((i64)(t2 - t3))) / 2;
    i64 d = ((i64)(t3 - t0)) - ((i64)(t2 - t1));
    *delay = d < 0 ? 0 : d;
    return 1;
}

/* ---------------- 检查更新:版本比较 + 极简 JSON 取字符串字段 ---------------- */
/* 显示用:去掉前导 v(GitHub 的 tag 常写作 v1.2,界面里统一加 "v" 前缀) */
static const char* ver_show(const char* v) { return (*v == 'v' || *v == 'V') ? v + 1 : v; }

/* 点分数字版本比较("1.10" > "1.9",忽略前导 v);remote 比 local 新返回 1 */
static int ver_newer(const char* remote, const char* local) {
    if (*remote == 'v' || *remote == 'V') remote++;
    if (*local == 'v' || *local == 'V') local++;
    for (int i = 0; i < 4; i++) {
        u32 a = 0, b = 0;
        while (*remote >= '0' && *remote <= '9') a = a * 10 + (u32)(*remote++ - '0');
        while (*local >= '0' && *local <= '9') b = b * 10 + (u32)(*local++ - '0');
        if (a != b) return a > b;
        if (*remote == '.') remote++;
        if (*local == '.') local++;
    }
    return 0;
}

static int json_hex4(const char* p) {
    int v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i]; int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return -1;
        v = v * 16 + d;
    }
    return v;
}
static int json_put_utf8(char* o, int n, int cap, u32 cp) {
    if (cp < 0x80) { if (n + 1 < cap) o[n++] = (char)cp; }
    else if (cp < 0x800) { if (n + 2 < cap) { o[n++] = (char)(0xC0 | (cp >> 6)); o[n++] = (char)(0x80 | (cp & 63)); } }
    else if (cp < 0x10000) { if (n + 3 < cap) { o[n++] = (char)(0xE0 | (cp >> 12)); o[n++] = (char)(0x80 | ((cp >> 6) & 63)); o[n++] = (char)(0x80 | (cp & 63)); } }
    else { if (n + 4 < cap) { o[n++] = (char)(0xF0 | (cp >> 18)); o[n++] = (char)(0x80 | ((cp >> 12) & 63)); o[n++] = (char)(0x80 | ((cp >> 6) & 63)); o[n++] = (char)(0x80 | (cp & 63)); } }
    return n;
}
static int json_is_ws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* 整个文档是否完整:最后一个非空白字符必须是 '}'(防止下载到一半的内容) */
static int json_complete(const char* s) {
    const char* e = s; while (*e) e++;
    while (e > s && json_is_ws(e[-1])) e--;
    return e > s && e[-1] == '}';
}

/* 在 JSON 文本里按"键"取字符串值(忽略嵌套层级,只匹配真正的键,不会误匹配值里的文字)。
   解码 \n \t \r \" \\ \/ \uXXXX(含代理对)为 UTF-8。成功返回 1。 */
static int json_str(const char* s, const char* key, char* out, int cap) {
    int kl = 0; while (key[kl]) kl++;
    while (*s) {
        if (*s != '"') { s++; continue; }
        const char* st = ++s;
        while (*s && *s != '"') { if (*s == '\\' && s[1]) s++; s++; }
        if (!*s) return 0;
        const char* en = s++;
        const char* q = s; while (json_is_ws(*q)) q++;
        if (*q != ':' || (int)(en - st) != kl) continue;
        int eq = 1; for (int i = 0; i < kl; i++) if (st[i] != key[i]) { eq = 0; break; }
        if (!eq) continue;
        q++; while (json_is_ws(*q)) q++;
        if (*q != '"') return 0;
        q++;
        int n = 0;
        while (*q && *q != '"') {
            u32 c = (u8)*q++;
            if (c == '\\') {
                c = (u8)*q++;
                if (c == 'n') c = '\n'; else if (c == 't') c = '\t'; else if (c == 'r') c = '\r';
                else if (c == 'u') {
                    int cp = json_hex4(q); if (cp < 0) return 0; q += 4;
                    if (cp >= 0xD800 && cp < 0xDC00 && q[0] == '\\' && q[1] == 'u') {
                        int lo = json_hex4(q + 2);
                        if (lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); q += 6; }
                    }
                    n = json_put_utf8(out, n, cap, (u32)cp); continue;
                }
            }
            if (n + 1 < cap) out[n++] = (char)c;
        }
        if (*q != '"') { out[0] = 0; return 0; }  /* 没有结尾引号:内容被截断,清空已写入的半截内容 */
        if (n > 0) {                              /* 缓冲区装不下时被截断:去掉末尾不完整的 UTF-8 字符 */
            int i = n - 1; while (i > 0 && ((u8)out[i] & 0xC0) == 0x80) i--;
            u8 lead = (u8)out[i]; int need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
            if (n - i < need) n = i;
        }
        out[n] = 0;
        return 1;
    }
    return 0;
}
#endif

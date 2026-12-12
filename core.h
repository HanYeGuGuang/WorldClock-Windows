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
#endif

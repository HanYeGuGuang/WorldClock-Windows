#include <stdio.h>
#include <string.h>
#include "core.h"
int main(void){
  int bad=0;
  #define CHECK(c) do{ if(!(c)){printf("FAIL line %d: %s\n",__LINE__,#c);bad=1;} }while(0)
  CHECK(udiv64(0,7)==0); CHECK(udiv64(100,7)==14); CHECK(udiv64(600000000ULL*480,600000000ULL)==480);
  CHECK(udiv64(0xFFFFFFFFFFFFFFFFULL,10)==1844674407370955161ULL);
  CHECK(ticks_to_ms(123456789)==12345); CHECK(ticks_to_ms(-123456789)==-12345); CHECK(ticks_to_ms(0)==0);
  /* 2026-12-11 13:55:00 UTC 的 unix 秒 */
  u64 unix_s = 1797000900ULL; /* 近似值,仅用于往返检验 */
  u64 ntp_s = unix_s + 2208988800ULL;
  u64 ticks = ntp_to_ticks((u32)ntp_s, 0x80000000u);   /* +0.5 s */
  u64 expect = (unix_s + 11644473600ULL) * 10000000ULL + 5000000ULL;
  CHECK(ticks==expect);
  /* 构造应答:本机慢 2 秒,往返 100ms 对称 */
  u64 srv = expect;                     /* 服务器真实时间 */
  u64 t0 = srv - 20000000ULL - 1000000ULL;   /* 本机慢 2s,真实发送时刻为 srv-100ms */
  u64 t3 = t0 + 1000000ULL;                 /* 往返 100ms */
  u64 t1 = srv - 500000ULL + 20000000ULL*0; /* 服务器收到:真实时间 */
  (void)t1;
  u8 pkt[48]; memset(pkt,0,48); pkt[0]=0x24; pkt[1]=2;
  /* 反向把 ticks 写成 NTP 时间戳 */
  u64 s1 = srv - 500000ULL, s2 = srv - 500000ULL + 1ULL; /* t1≈t2 */
  #define PUT(off,tk) do{ u64 secs = (tk)/10000000ULL - 9435484800ULL; u64 fr=(((tk)%10000000ULL)<<32)/10000000ULL; \
    u32 ss=(u32)secs, ff=(u32)fr; for(int i=0;i<4;i++){pkt[off+i]=(u8)(ss>>(24-8*i)); pkt[off+4+i]=(u8)(ff>>(24-8*i));} }while(0)
  PUT(32,s1); PUT(40,s2);
  i64 off,dl;
  CHECK(ntp_compute(pkt,48,t0,t3,&off,&dl));
  printf("offset=%lld ms (期望约 2000), delay=%lld ms (期望约 100)\n",(long long)ticks_to_ms(off),(long long)ticks_to_ms(dl));
  CHECK(ticks_to_ms(off)>=1999 && ticks_to_ms(off)<=2001);
  CHECK(ticks_to_ms(dl)>=99 && ticks_to_ms(dl)<=101);
  pkt[1]=0; CHECK(!ntp_compute(pkt,48,t0,t3,&off,&dl)); pkt[1]=2;
  pkt[0]=0xE4; CHECK(!ntp_compute(pkt,48,t0,t3,&off,&dl)); pkt[0]=0x24;
  CHECK(!ntp_compute(pkt,40,t0,t3,&off,&dl));

  /* ---- 检查更新相关 ---- */
  CHECK(ver_newer("1.2","1.1")); CHECK(!ver_newer("1.1","1.1")); CHECK(!ver_newer("1.0","1.1"));
  CHECK(ver_newer("1.10","1.9")); CHECK(ver_newer("v2.0.0","1.9.9")); CHECK(!ver_newer("1.1.0","1.1"));
  CHECK(ver_newer("1.1.1","1.1")); CHECK(!ver_newer("abc","1.1")); CHECK(!ver_newer("","1.1"));
  { char o[64];
    const char* js="{\"notes\":\"含 \\\"version\\\": 9.9 的说明\",\"version\" : \"1.2\", \"download\":{\"windows\":\"https://x/w.exe\"},\"url\":\"https://x/\"}";
    CHECK(json_str(js,"version",o,64) && !strcmp(o,"1.2"));          /* 不会误匹配 notes 值里的文字 */
    CHECK(json_str(js,"windows",o,64) && !strcmp(o,"https://x/w.exe")); /* 嵌套对象里的键 */
    CHECK(json_str(js,"url",o,64) && !strcmp(o,"https://x/"));
    CHECK(json_str(js,"notes",o,64) && !strcmp(o,"含 \"version\": 9.9 的说明"));
    CHECK(!json_str(js,"linux",o,64));
    CHECK(json_str("{\"n\":\"a\\nb\\u4e16\\ud83d\\ude00\"}","n",o,64) && !strcmp(o,"a\nb世😀"));
    CHECK(!json_str("{\"n\":5}","n",o,64));                           /* 非字符串 */
    CHECK(!json_str("{\"n\":\"abc",   "n",o,64));                     /* 截断 */
    { char z[16]="xx"; CHECK(!json_str("{\"n\":\"abc","n",z,16) && z[0]==0); }   /* 失败时输出被清空 */
    CHECK(json_complete("{\"a\":1}  \n")); CHECK(!json_complete("{\"a\":1")); CHECK(!json_complete(""));
    char small[4]; CHECK(json_str("{\"n\":\"abcdefgh\"}","n",small,4) && !strcmp(small,"abc")); /* 不越界 */
  }
  printf(bad?"测试失败\n":"核心逻辑测试全部通过\n");
  return bad;
}

// Airport Wind - tower style wind display for VATSIM controllers.
// Native Windows program (GDI+, WinINet), no browser and nothing to install. For simulation only.
//
// Airport: the one you are connected at (LPFR_TWR = LPFR); at a centre, the first one asked for with .QD in EuroScope.
//          It comes from the Radar Tools plugin (or Airport-Wind.dll) through %LOCALAPPDATA%\RadarTools\dados.js, or from your VATSIM ID.
// Wind:    the METAR of the VATSIM network. Three sensors per runway, as at Faro: 412 m from one threshold, the middle, 414 m from the other.
//          The value of each real sensor is not public, so each one is estimated (EST) from the METAR: 2 minute mean on top, VAR and gust of the
//          last 10 minutes, and the wind of the moment (INS). It depends only on the UTC time and the METAR: every computer shows the same.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wininet.h>
#include <objidl.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
using namespace Gdiplus; typedef std::string Str; typedef std::vector<Str> Strs;
#define VERSION L"1.0.0"
static const double RAD = 3.14159265358979323846 / 180;

// ---------------------------------------------------------------- small helpers
static Str up(Str s) { for (char &c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
static bool isIcao(const Str &s) { if (s.size() != 4) return false; for (char c : s) if (c < 'A' || c > 'Z') return false; return true; }
static bool dig(char c) { return c >= '0' && c <= '9'; }
static Strs split(const Str &s, char sep) { Strs o; size_t i = 0; for (;;) { size_t j = s.find(sep, i); o.push_back(s.substr(i, j == Str::npos ? Str::npos : j - i)); if (j == Str::npos) return o; i = j + 1; } }
static Strs words(const Str &s) { Strs o; Str w; for (char c : s + " ") if (c == ' ' || c == '\n' || c == '\r' || c == '\t') { if (!w.empty()) o.push_back(w); w.clear(); } else w += c; return o; }
static Str pad(int v, int n) { char b[16]; snprintf(b, sizeof b, "%0*d", n, v); return b; }
static Str num(double v, int dec = 0) { char b[32]; snprintf(b, sizeof b, "%.*f", dec, v); return b; }
static std::wstring wide(const Str &s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
static double nowS() { FILETIME f; GetSystemTimeAsFileTime(&f); return (double)(((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime) / 1e7 - 11644473600.0; }
static time_t mkUtc(int y, int mo, int d, int h, int mi) { y -= mo <= 2; long era = (y >= 0 ? y : y - 399) / 400; unsigned yo = (unsigned)(y - era * 400), dy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1, de = yo * 365 + yo / 4 - yo / 100 + dy; return ((time_t)era * 146097 + (time_t)de - 719468) * 86400 + h * 3600 + mi * 60; }
static SYSTEMTIME utc() { SYSTEMTIME t; GetSystemTime(&t); return t; }

// ---------------------------------------------------------------- settings (%LOCALAPPDATA%\RadarTools\airport-wind.ini)
static std::wstring g_dir, g_ini, g_test;
static Str cfg(const Str &k, const Str &d = "") { wchar_t b[300]; GetPrivateProfileStringW(L"wind", wide(k).c_str(), wide(d).c_str(), b, 300, g_ini.c_str()); Str o; for (wchar_t *p = b; *p; p++) o += (char)*p; return o; }
static int cfgI(const Str &k, int d) { return atoi(cfg(k, num(d)).c_str()); }
static void cfgSet(const Str &k, const Str &v) { WritePrivateProfileStringW(L"wind", wide(k).c_str(), v.empty() ? 0 : wide(v).c_str(), g_ini.c_str()); }
static void cfgSet(const Str &k, int v) { cfgSet(k, num(v)); }

// ---------------------------------------------------------------- airports (OurAirports, public domain): ICAO|name|lat|lon|elev ft|runway;...
struct Rwy { double hdg; Str opp; int len, el; };
struct Apt { Str name; int el = 0; std::map<Str, Rwy> r; Str pref; };
static const char *g_db = 0; static size_t g_dbN = 0; static std::map<Str, Apt> g_ap;
static void dbLoad() { HRSRC r = FindResourceW(0, L"APTS", (LPCWSTR)RT_RCDATA); if (r) { g_db = (const char *)LockResource(LoadResource(0, r)); g_dbN = SizeofResource(0, r); } }
static const Apt *apt(const Str &ic) {
    auto it = g_ap.find(ic); if (it != g_ap.end()) return it->second.r.empty() ? 0 : &it->second; Apt a; if (isIcao(ic) && g_db) {
        const char *p = g_db, *e = g_db + g_dbN;                                              // sorted: one line per airport
        while (p < e) { if (e - p > 5 && p[4] == '|' && !memcmp(p, ic.data(), 4)) break; p = (const char *)memchr(p, '\n', e - p); if (!p) break; p++; }
        if (p && p < e) { const char *q = (const char *)memchr(p, '\n', e - p); Strs f = split(Str(p, q ? q - p : e - p), '|'); if (f.size() > 5) {
            a.name = f[1]; a.el = atoi(f[4].c_str()); for (const Str &s : split(f[5], ';')) { Strs v = split(s, ','); if (v.size() < 10) continue; const double h = atof(v[2].c_str()); const int L = atoi(v[3].c_str()); a.r[v[0]] = { h, v[1], L, atoi(v[8].c_str()) }; a.r[v[1]] = { fmod(h + 180, 360) ? fmod(h + 180, 360) : 360, v[0], L, atoi(v[9].c_str()) }; if (a.pref.empty()) a.pref = v[0]; } } }
        if (ic == "LPFR" && a.r.size()) { a.pref = "28"; a.r["28"].hdg = 280; a.r["10"].hdg = 100; a.r["28"].el = 18; a.r["10"].el = 24; a.r["28"].len = a.r["10"].len = 2490; }
        else if (ic == "LPPT") a.pref = "02"; else if (ic == "LPPR") a.pref = "35"; else if (ic == "LPMA") a.pref = "05"; if (!a.r.count(a.pref) && a.r.size()) a.pref = a.r.begin()->first; }
    g_ap[ic] = a; return a.r.empty() ? 0 : &g_ap[ic];
}

// ---------------------------------------------------------------- METAR
struct Wind { bool ok = false, vrb = false; int d = 0, s = 0, g = 0; int v0 = -1, v1 = -1; };
struct Metar { Str raw, t, a, pw; Wind w; bool cavok = false, temp = false; int vis = -1, tt = 0, dp = 0, q = 0, ceil = 99999; std::vector<std::pair<Str, int>> cld; struct V { Str r, p; int v; }; std::vector<V> rvr; bool vmc = false; };
static bool allDig(const Str &s, size_t a, size_t b) { if (b > s.size() || a >= b) return false; for (size_t i = a; i < b; i++) if (!dig(s[i])) return false; return true; }
static Metar parseM(Str raw) {
    Metar m; while (!raw.empty() && (raw.back() == '=' || raw.back() == '\n' || raw.back() == '\r' || raw.back() == ' ')) raw.pop_back(); m.raw = raw; Strs W = words(raw); m.vis = 9999; bool trend = false; Str prev;
    for (size_t i = 0; i < W.size(); i++) {
        const Str &w = W[i]; const size_t n = w.size(); if (w == "RMK" || w == "TEMPO" || w == "BECMG" || w == "NOSIG") trend = true; if (i == 0 && isIcao(w)) continue;
        if (m.t.empty() && n == 7 && w[6] == 'Z' && allDig(w, 0, 6)) { m.t = w.substr(0, 6); continue; } if (trend) { if (m.a.empty() && n == 5 && w[0] == 'A' && allDig(w, 1, 5)) {} else continue; }
        size_t u = Str::npos; double k = 1; if (n > 6 && (u = w.rfind("KT")) == n - 2) k = 1; else if (n > 7 && (u = w.rfind("MPS")) == n - 3) k = 1.94384; else if (n > 7 && (u = w.rfind("KMH")) == n - 3) k = .539957; else u = Str::npos;
        if (u != Str::npos && !m.w.ok && (allDig(w, 0, 3) || w.substr(0, 3) == "VRB")) {
            size_t g = w.find('G', 3); Str sp = w.substr(3, (g == Str::npos ? u : g) - 3); if (sp.empty() || !allDig(sp, 0, sp.size())) continue; m.w.ok = true; m.w.vrb = w[0] == 'V'; m.w.s = (int)floor(atoi(sp.c_str()) * k + .5); m.w.d = m.w.vrb ? 0 : atoi(w.substr(0, 3).c_str()); if (!m.w.vrb && !m.w.d && m.w.s) m.w.d = 360; if (g != Str::npos) m.w.g = (int)floor(atoi(w.substr(g + 1, u - g - 1).c_str()) * k + .5); continue; }
        if (n == 7 && w[3] == 'V' && allDig(w, 0, 3) && allDig(w, 4, 7)) { m.w.v0 = atoi(w.c_str()); m.w.v1 = atoi(w.c_str() + 4); continue; }
        if (w == "CAVOK") { m.cavok = true; m.vis = 9999; continue; }
        if ((n == 4 || (n == 7 && w.substr(4) == "NDV")) && allDig(w, 0, 4) && !m.t.empty()) { m.vis = atoi(w.substr(0, 4).c_str()); continue; }
        if (n > 2 && w.substr(n - 2) == "SM") { Str v = w.substr(0, n - 2); bool P = v[0] == 'P'; if (P || v[0] == 'M') v = v.substr(1); double x; size_t f = v.find('/'); if (f == Str::npos) x = atof(v.c_str()); else { x = atof(v.c_str()) / max(1.0, atof(v.c_str() + f + 1)); if (prev.size() == 1 && dig(prev[0])) x += prev[0] - '0'; } m.vis = P || x >= 7 ? 9999 : (int)floor(x * 1609 + .5); continue; }
        if (n >= 5 && w[0] == 'R' && allDig(w, 1, 3) && w.find('/') != Str::npos) { size_t s = w.find('/'); Metar::V v; v.r = w.substr(1, s - 1); size_t q = s + 1; if (q < n && (w[q] == 'P' || w[q] == 'M')) v.p = w.substr(q++, 1); if (allDig(w, q, q + 4)) { v.v = atoi(w.substr(q, 4).c_str()); if (w.find("FT") != Str::npos) v.v = (int)(v.v * .3048); m.rvr.push_back(v); } continue; }
        { Str k3 = w.substr(0, 3), k2 = w.substr(0, 2); if ((k3 == "FEW" || k3 == "SCT" || k3 == "BKN" || k3 == "OVC") && allDig(w, 3, 6)) { m.cld.push_back({ k3, atoi(w.substr(3, 3).c_str()) * 100 }); continue; } if (k2 == "VV" && allDig(w, 2, 5)) { m.cld.push_back({ "VV", atoi(w.substr(2, 3).c_str()) * 100 }); continue; } }
        { size_t s = w.find('/'); if (s != Str::npos && !m.temp && n >= 5 && n <= 7) { Str a = w.substr(0, s), b = w.substr(s + 1); auto T = [](Str x, int &o) { bool neg = !x.empty() && x[0] == 'M'; if (neg) x = x.substr(1); if (x.size() != 2 || !dig(x[0]) || !dig(x[1])) return false; o = atoi(x.c_str()) * (neg ? -1 : 1); return true; }; if (T(a, m.tt) && T(b, m.dp)) { m.temp = true; continue; } } }
        if (n == 5 && w[0] == 'Q' && allDig(w, 1, 5)) { m.q = atoi(w.c_str() + 1); continue; }
        if (n == 5 && w[0] == 'A' && allDig(w, 1, 5)) { m.a = w.substr(1, 2) + "." + w.substr(3); if (!m.q) m.q = (int)floor(atof(m.a.c_str()) * 33.8639 + .5); continue; }
        if (m.pw.empty() && !m.t.empty()) { Str x = w; if (x[0] == '-' || x[0] == '+') x = x.substr(1); if (x.substr(0, 2) == "VC") x = x.substr(2); static const char *C = "MI BC PR DR BL SH TS FZ DZ RA SN SG PL GR GS BR FG FU HZ DU SA SQ"; bool ok = x.size() >= 2 && x.size() <= 8 && x.size() % 2 == 0; for (size_t j = 0; ok && j < x.size(); j += 2) { const char *p = strstr(C, x.substr(j, 2).c_str()); if (!p || (p - C) % 3) ok = false; } if (ok) m.pw = w; }
        prev = w;
    }
    for (auto &c : m.cld) if (c.first != "FEW" && c.first != "SCT") m.ceil = min(m.ceil, c.second); m.vmc = m.vis >= 5000 && m.ceil >= 1500; return m;
}
static double mTime(const Metar &m) { if (m.t.size() != 6) return 0; SYSTEMTIME n = utc(); const int d = atoi(m.t.substr(0, 2).c_str()), h = atoi(m.t.substr(2, 2).c_str()), mi = atoi(m.t.substr(4).c_str()); int y = n.wYear, mo = n.wMonth; double t = (double)mkUtc(y, mo, d, h, mi); if (t > nowS() + 3600) { if (--mo < 1) { mo = 12; y--; } t = (double)mkUtc(y, mo, d, h, mi); } return t; }

// ---------------------------------------------------------------- live data
struct Pt { double t, k, tt, p; };
struct Data { std::map<Str, Metar> wx; std::vector<Metar> hist; Str taf, histAp; std::vector<Pt> ip; struct A { Str cs, code, txt; }; std::vector<A> atis; bool net = false; Str cidPos; } D;
static CRITICAL_SECTION g_cs; struct Lock { Lock() { EnterCriticalSection(&g_cs); } ~Lock() { LeaveCriticalSection(&g_cs); } };
static HWND g_w; static HANDLE g_wake; static Str g_apt = "LPFR"; static volatile bool g_quit = false;
static struct Es { bool on = false; Str wa, ap, rw; std::map<Str, Str> act; } ES;
static Str readFile(const std::wstring &p, double *age = 0) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return ""; FILETIME f; if (age && GetFileTime(h, 0, 0, &f)) *age = nowS() - ((double)(((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime) / 1e7 - 11644473600.0);
    Str s; char b[16384]; DWORD n; while (ReadFile(h, b, sizeof b, &n, 0) && n) s.append(b, n); CloseHandle(h); return s;
}
static Str get(const Str &url, const wchar_t *test) {
    if (!g_test.empty()) return readFile(g_test + L"\\" + test); static HINTERNET net = 0; if (!net) { net = InternetOpenW(L"Airport-Wind/1.0", INTERNET_OPEN_TYPE_PRECONFIG, 0, 0, 0); BOOL y = TRUE; DWORD t = 15000; InternetSetOptionW(net, INTERNET_OPTION_HTTP_DECODING, &y, sizeof y); InternetSetOptionW(net, INTERNET_OPTION_CONNECT_TIMEOUT, &t, sizeof t); InternetSetOptionW(net, INTERNET_OPTION_RECEIVE_TIMEOUT, &t, sizeof t); }
    Str s; HINTERNET h = InternetOpenUrlW(net, wide(url).c_str(), L"Accept-Encoding: gzip, deflate\r\n", (DWORD)-1, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE | INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI, 0); if (!h) return s;
    DWORD st = 0, z = sizeof st; HttpQueryInfoW(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &st, &z, 0); char b[16384]; DWORD n; if (st == 200) while (InternetReadFile(h, b, sizeof b, &n) && n && s.size() < 20000000) s.append(b, n); InternetCloseHandle(h); return s;
}
// the few JSON values that are needed
static size_t jEnd(const Str &s, size_t i) { int d = 0; bool q = false; for (; i < s.size(); i++) { const char c = s[i]; if (q) { if (c == '\\') i++; else if (c == '"') q = false; } else if (c == '"') q = true; else if (c == '{' || c == '[') d++; else if ((c == '}' || c == ']') && --d == 0) return i + 1; } return s.size(); }
static Str jStr(const Str &s, size_t &i) { Str o; for (i++; i < s.size() && s[i] != '"'; i++) { char c = s[i]; if (c == '\\' && i + 1 < s.size()) { c = s[++i]; if (c == 'n' || c == 'r' || c == 't') c = ' '; else if (c == 'u') { unsigned v = strtoul(s.substr(i + 1, 4).c_str(), 0, 16); i += 4; c = v < 128 ? (char)v : '?'; } } o += c; } i++; return o; }
static Str jGet(const Str &o, const char *k) { Str key = Str("\"") + k + "\":"; size_t i = o.find(key); if (i == Str::npos) return ""; i += key.size(); while (i < o.size() && o[i] == ' ') i++; if (i >= o.size()) return ""; if (o[i] == '"') return jStr(o, i); if (o[i] == '[') { Str r; size_t e = jEnd(o, i); for (i++; i < e;) { if (o[i] == '"') { if (!r.empty()) r += " "; r += jStr(o, i); } else i++; } return r; } size_t e = o.find_first_of(",}", i); Str v = o.substr(i, e - i); return v == "null" ? "" : v; }
static std::vector<Str> jArr(const Str &s, size_t i) { std::vector<Str> v; i = s.find('[', i); if (i == Str::npos) return v; size_t e = jEnd(s, i); for (i++; i < e; i++) if (s[i] == '{') { size_t j = jEnd(s, i); v.push_back(s.substr(i, j - i)); i = j - 1; } return v; }
static void redraw() { if (g_w) PostMessageW(g_w, WM_APP, 0, 0); }
static DWORD WINAPI netLoop(void *) {
    double tM = 0, tA = 0, tH = 0, tI = 0, tC = 0; Str last;
    while (!g_quit) {
        Str ic; { Lock l; ic = g_apt; } const double n = nowS(); if (ic != last) { tM = tH = tI = 0; last = ic; }
        if (n - tM > 60) { tM = n; Str s = get("https://metar.vatsim.net/" + ic, (L"metar_" + wide(ic) + L".txt").c_str()); size_t e = s.find('\n'); if (e != Str::npos) s = s.substr(0, e); if (s.substr(0, 4) == ic) { Metar m = parseM(s); Lock l; D.wx[ic] = m; D.net = true; } else if (s.empty()) { tM = n - 45; Lock l; D.net = false; } redraw(); }
        if (n - tA > 30) { tA = n; Str s = get("https://data.vatsim.net/v3/afv-atis-data.json", L"atis.json"); if (s.size() > 1) { std::vector<Data::A> v; for (const Str &o : jArr(s, 0)) v.push_back({ up(jGet(o, "callsign")), jGet(o, "atis_code"), up(jGet(o, "text_atis")) }); Lock l; D.atis = v; } redraw(); }
        if (n - tC > 60) { tC = n; const Str cid = cfg("cid"); bool es; { Lock l; es = ES.on; } Str pos; if (!cid.empty() && !es) { Str s = get("https://data.vatsim.net/v3/vatsim-data.json", L"vatsim.json"); size_t i = s.find("\"controllers\":"); if (i != Str::npos) for (const Str &o : jArr(s, i)) if (jGet(o, "cid") == cid && atoi(jGet(o, "facility").c_str()) > 1) pos = up(jGet(o, "callsign")); } { Lock l; D.cidPos = pos; } redraw(); }
        if (n - tH > 300) { tH = n; Str s = get("https://api.met.no/weatherapi/tafmetar/1.0/metar.txt?icao=" + ic, L"hist.txt"), f = get("https://api.met.no/weatherapi/tafmetar/1.0/taf.txt?icao=" + ic, L"taf.txt"); std::vector<Metar> v; for (const Str &l : split(s, '\n')) if (l.substr(0, 4) == ic) v.push_back(parseM(l)); Str t; for (const Str &x : split(f, '=')) { Str y; for (const Str &w : words(x)) y += (y.empty() ? "" : " ") + w; if (!y.empty()) t = y; } Lock l; D.hist = v; D.taf = t; D.histAp = ic; redraw(); }
        if (ic == "LPFR" && n - tI > 600) {                                                   // the aerodrome station of the Portuguese weather service (10 min mean)
            tI = n; Str s = get("https://api.ipma.pt/open-data/observation/meteorology/stations/observations.json", L"ipma.json"); std::map<double, Pt> v;
            for (size_t i = 0; (i = s.find("\"1200554\":", i)) != Str::npos; i += 11) { const size_t b = s.find_first_not_of(" \r\n", i + 10); if (b == Str::npos || s[b] != '{') continue; size_t e = jEnd(s, b), k = 0; int bal = 0; for (size_t j = i; j-- > 0;) { if (s[j] == '}') bal++; else if (s[j] == '{') { if (!bal) { k = j; break; } bal--; } } Str h = k >= 24 ? s.substr(k - 24, 24) : s.substr(0, k); size_t q = h.find("\"20"); if (q == Str::npos) continue; q++; int y, mo, d, hh, mi; if (sscanf(h.c_str() + q, "%d-%d-%dT%d:%d", &y, &mo, &d, &hh, &mi) != 5) continue; Str o = s.substr(b, e - b); double kmh = atof(jGet(o, "intensidadeVentoKM").c_str()); if (jGet(o, "intensidadeVentoKM").empty() || kmh < 0) continue; double t = (double)mkUtc(y, mo, d, hh, mi); v[t] = { t, kmh / 1.852, atof(jGet(o, "temperatura").c_str()), atof(jGet(o, "pressao").c_str()) }; }
            Lock l; D.ip.clear(); for (auto &x : v) D.ip.push_back(x.second); redraw(); }
        WaitForSingleObject(g_wake, 1000);
    }
    return 0;
}
static void esRead() {                                                                        // what the plugin says: my airport, and the active runway of each airport
    double age = 1e9; Str s = readFile(g_dir + L"\\dados.js", &age); Es e; e.on = age < 60 && s.size() > 20;
    if (e.on) { auto V = [&](const char *k) { Str key = Str(",") + k + ":\""; size_t i = s.find(key); if (i == Str::npos) return Str(); i += key.size(); return s.substr(i, s.find('"', i) - i); }; e.wa = V("wa"); e.ap = V("ap"); e.rw = V("rw"); size_t i = s.find(",act:{"); if (i != Str::npos) for (i += 6; i + 6 < s.size() && s[i] != '}';) { Str a = s.substr(i, 4); size_t q = s.find('"', i), r = s.find('"', q + 1); if (r == Str::npos) break; e.act[a] = s.substr(q + 1, r - q - 1); i = r + 1; if (s[i] == ',') i++; } }
    Lock l; ES = e;
}

// ---------------------------------------------------------------- airport and runway
static Str myApt() { if (ES.on && !ES.wa.empty()) return ES.wa; if (D.cidPos.size() > 5 && D.cidPos[4] == '_' && apt(D.cidPos.substr(0, 4))) return D.cidPos.substr(0, 4); return ""; }
static Str g_arg;                                                                             // Airport-Wind.exe LPPT: always that one
static void newApt(const Str &a); 
static void follow() { if (!g_arg.empty() || !cfg("aptfix").empty()) return; Str a = myApt(); if (!a.empty() && a != g_apt && apt(a)) newApt(a); }
static Strs atisOf(const Str &ic) { Strs v; for (auto &a : D.atis) if (a.cs.substr(0, 4) == ic) v.push_back(a.txt); return v; }
static Str letter(const Str &ic) { const Data::A *b = 0; for (auto &a : D.atis) if (a.cs.substr(0, 4) == ic && (!b || (b->cs.find("_D_") != Str::npos && a.cs.find("_D_") == Str::npos))) b = &a; return b ? b->code.empty() ? "-" : b->code : "-"; }
static Str atisRwy(const Str &ic) {                                                           // the first runway the ATIS talks about
    const Apt *A = apt(ic); static const char *N[] = { "ZERO", "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE" }; static const char *K[] = { "RWY", "RWYS", "RUNWAY", "RUNWAYS", "LANDING", "LDG", "ARRIVAL", "ARRIVALS", "APCH", "APPROACH" };
    for (const Str &x : atisOf(ic)) { Str c; for (char ch : x) c += (ch >= 'A' && ch <= 'Z') || dig(ch) ? ch : ' '; Strs W = words(c), V; for (Str w : W) { for (int i = 0; i < 10; i++) if (w == N[i]) w = Str(1, (char)('0' + i)); if (w == "TREE") w = "3"; if (w == "FOWER") w = "4"; if (w == "FIFE") w = "5"; if (w == "NINER") w = "9"; if (w == "LEFT") w = "L"; if (w == "RIGHT") w = "R"; if (w == "CENTER" || w == "CENTRE") w = "C"; if (!V.empty() && w.size() == 1 && dig(w[0]) && V.back().size() == 1 && dig(V.back()[0])) V.back() += w; else if (!V.empty() && (w == "L" || w == "R" || w == "C") && V.back().size() == 2 && allDig(V.back(), 0, 2)) V.back() += w; else { if (w.size() > 3 && w.substr(0, 3) == "RWY" && dig(w[3])) { V.push_back("RWY"); w = w.substr(3); } V.push_back(w); } }
        int nr = 0; for (const Str &w : V) { bool k = false; for (const char *q : K) if (w == q) k = true; if (k) { nr = 5; continue; } if (nr-- <= 0) continue; if (w.size() >= 2 && w.size() <= 3 && allDig(w, 0, 2)) { if (A->r.count(w)) return w; if (w.size() == 2) for (auto &r : A->r) if (r.first.substr(0, 2) == w) return r.first; } } }
    return "";
}
static Str rwyNow() {                                                                         // by hand, from EuroScope, from the ATIS, or the wind
    const Apt *A = apt(g_apt); Str m = cfg("rwy_" + g_apt); if (A->r.count(m)) return m; if (ES.on) { auto i = ES.act.find(g_apt); Str r = i != ES.act.end() ? i->second : ES.ap == g_apt ? ES.rw : ""; if (A->r.count(r)) return r; } m = atisRwy(g_apt); if (!m.empty()) return m;
    const Wind &w = D.wx[g_apt].w; if (!w.ok || w.vrb || w.s < 5) return A->pref; Str b = A->pref; double bh = w.s * cos((w.d - A->r.at(b).hdg) * RAD); int bl = A->r.at(b).len; for (auto &r : A->r) { double h = w.s * cos((w.d - r.second.hdg) * RAD); if (h > bh + .5 || (h > bh - .5 && bh < 0 && h > 0) || (h > bh - .1 && b != A->pref && r.second.len > bl)) { b = r.first; bh = h; bl = r.second.len; } } return b;
}
static struct { Str a, b; double h = 280; int ea = 0, eb = 0, len = 2490; double x[3] = { 412, 1190, 2076 }; int seed = 0; } RW;      // a = the end drawn on the left
static Str rwSet() {
    const Apt *A = apt(g_apt); const Str u = rwyNow(), o = A->r.at(u).opp; const bool F = g_apt == "LPFR", fl = cfgI("flip_" + g_apt, 0) != 0; Str a = F ? "28" : A->r.at(u).hdg <= 180 ? u : o; if (fl) a = A->r.at(a).opp; const Rwy &r = A->r.at(a);
    RW.a = a; RW.b = r.opp; RW.h = r.hdg; RW.ea = r.el; RW.eb = A->r.at(r.opp).el; RW.len = r.len ? r.len : 2000; const double q = min(412.0, RW.len * .17); if (F && !fl) { RW.x[0] = 412; RW.x[1] = 1190; RW.x[2] = 2076; } else { RW.x[0] = q; RW.x[1] = RW.len / 2.0; RW.x[2] = RW.len - q; }
    long long s = 0; for (char c : g_apt) s = s * 26 + c - 65; RW.seed = F ? 0 : (int)(s % 99991 * 7); return u;
}

// ---------------------------------------------------------------- the wind at each sensor
static double hs(int n, int s) { unsigned h = ((unsigned)n ^ ((unsigned)s * 0x9E3779B1u)) * 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16; h *= 0x27D4EB2Fu; return (h ^ (h >> 15)) / 4294967296.0; }
static double gn(int n, int s) { return 2 * (hs(n, s) + hs(n, s + 5000) + hs(n, s + 9000) - 1.5); }
static double ns(double t, double p, int s) { s += RW.seed; const double x = t / p + s % 1009 * .37, n = floor(x), f = x - n, k = f * f * (3 - 2 * f), a = gn((int)n, s), b = gn((int)n + 1, s); return (a + (b - a) * k) * 1.16; }
static struct { bool ok = false; Wind cur, pre; double t = 0; Str ap; } WM;                    // the METAR of now and the one before: from one to the other in 8 minutes
static void wbase(const Metar &m) {
    if (!m.w.ok) { WM.ok = false; WM.t = 0; return; } const double t = mTime(m); if (WM.ap != g_apt) { WM.ok = false; WM.t = 0; WM.ap = g_apt; }
    if (t != WM.t || !WM.ok) { const Metar *h = 0; if (D.histAp == g_apt) for (auto &x : D.hist) if (x.w.ok && mTime(x) < t - 60 && (!h || mTime(x) > mTime(*h))) h = &x; const bool o = WM.ok && WM.t && t > WM.t; WM.pre = o ? WM.cur : h ? h->w : m.w; WM.cur = m.w; WM.t = t; WM.ok = true; } else WM.cur = m.w;
}
static double bd(const Wind &w, double t) { return w.vrb ? 360 * (.5 + .22 * ns(t, 1500, 77)) : w.d; }
static void spr(const Wind &w, double o[2]) { const double g = w.g ? (w.g - w.s) / 3.0 : 0, h = w.v0 >= 0 ? w.s * tan(min(60.0, ((w.v1 - w.v0 + 360) % 360) / 6.0) * RAD) : 0; o[0] = max(.16 * w.s + .3, g); o[1] = max(.13 * w.s + .35, h); }
static void inst(int k, double t, double &ox, double &oy) {                                   // 3 s wind at sensor k at second t, in knots
    const int i = k + 1; const double x = RW.x[k], f = max(0.0, min(1.0, (t - WM.t) / 480)), q = f * f * (3 - 2 * f), da = bd(WM.pre, t) * RAD, db = bd(WM.cur, t) * RAD, X = WM.pre.s * sin(da) * (1 - q) + WM.cur.s * sin(db) * q, Y = WM.pre.s * cos(da) * (1 - q) + WM.cur.s * cos(db) * q, S = hypot(X, Y), Dr = S > .1 ? atan2(X, Y) : db; double A[2], B[2]; spr(WM.pre, A); spr(WM.cur, B); const double su = A[0] + (B[0] - A[0]) * q, sv = A[1] + (B[1] - A[1]) * q;
    const double lag = max(-900.0, min(900.0, x * cos(RW.h * RAD - Dr - 3.14159265358979323846) / max(1.5, S * .5144))); auto e = [&](int s) { return 1.12 * (.28 * ns(t - lag, 780, s) + .34 * ns(t, 430, s + 10 * i) + .4 * ns(t - lag, 75, s + 1) + .3 * ns(t, 55, s + 10 * i + 1) + .55 * ns(t, 9, s + 10 * i + 2)); };
    const double u = max(0.0, S + su * e(100)), v = sv * e(300); ox = u * sin(Dr) + v * cos(Dr); oy = u * cos(Dr) - v * sin(Dr);
}
static int r10(double d) { int v = (int)floor(fmod(fmod(d, 360) + 360, 360) / 10 + .5) * 10; return v % 360 ? v % 360 : 360; }
struct Sens { bool ok = false; Wind w; Str id, is; };
static Sens sens(int k) {                                                                     // 2 min mean, extremes of 10 min, and now
    Sens o; if (!WM.ok) return o; const double T = floor(nowS() / 3) * 3; double vx[120], vy[120], x = 0, y = 0, p = 0, g = 0; for (int j = 0; j < 120; j++) { inst(k, T - j * 5, vx[j], vy[j]); g = max(g, hypot(vx[j], vy[j])); if (j < 24) { x += vx[j]; y += vy[j]; p += hypot(vx[j], vy[j]); } }
    const double s = p / 24, d = atan2(x, y) / RAD; o.ok = true; o.w.ok = true; o.w.s = (int)floor(s + .5); o.w.d = r10(d); if (g - s >= 10 || (WM.cur.g && g - s >= 6)) o.w.g = (int)floor(g + .5);
    double lo = 0, hi = 0; for (int j = 0; j < 120; j++) if (hypot(vx[j], vy[j]) > 1) { const double a = fmod(atan2(vx[j], vy[j]) / RAD - d + 540 + 360, 360) - 180; lo = min(lo, a); hi = max(hi, a); } if (o.w.s >= 3 && hi - lo >= 60 && hi - lo < 180) { o.w.v0 = r10(d + lo); o.w.v1 = r10(d + hi); } else if (o.w.s && hi - lo >= 180) o.w.vrb = true;
    const int ni = (int)floor(hypot(vx[0], vy[0]) + .5); o.id = ni ? pad(r10(atan2(vx[0], vy[0]) / RAD), 3) : "000"; o.is = num(ni); return o;
}

// ---------------------------------------------------------------- drawing: design units (1200 high), the width follows the screen
static bool g_night = true, g_ins = true, g_cw = true, g_qfe = false, g_hpa = true, g_full = true; static Str g_tab = "MAIN"; static Graphics *G; static double W = 1600, H = 1200, S = 1; static float g_al = 1, g_dim = 0;                       // g_dim: at night the panels of the ends that are not in use are dark
struct Hit { RectF r; Str id; }; static std::vector<Hit> g_hit; static POINT g_ms = { -1, -1 }; static DWORD g_msT = 0; static bool g_pick = false; static Str g_q, g_cid; static int g_fld = 0; static Strs g_res;
static Color col(unsigned c) {
    static const unsigned N[][2] = { {0x8f9ad2,0x061a3e},{0x10131e,0xffffff},{0x10131f,0xffffff},{0x9aa5dd,0x082250},{0xa9b3e6,0x092757},{0x8b95c9,0x123d74},{0xb6bee6,0x2672b4},{0x5b9dd9,0x144884},{0x9dbcff,0x3caaf0},{0x6f95f0,0x1478c8},{0xeef0fb,0x050a14},{0x8c96c4,0x16335c},{0x1c2036,0xf4f8ff},{0x14182c,0xffffff},{0x4c5582,0x9ab4dc},
        {0x5a6496,0x8aa6d2},{0x424b7c,0x8aa6d2},{0xc3cbf0,0x3a80d0},{0xa5afdf,0x2a5fa6},{0x7f9cec,0x0f4c92},{0x27305a,0xffffff},{0x22305e,0xf2f8ff},{0xd3daf7,0x3c82d2},{0xa5b0e2,0x184fa0},{0x7f8bc4,0x2a5fa6},{0x5d7fe0,0x2f9ae8},{0xf7f7fc,0x1476dc},{0xc3c8e4,0x0e3c8c},{0x8fa6dc,0x143870},
        {0x2b3fd0,0x6046f0},{0x4c4a63,0x080e18},{0xd6d8ea,0xffffff},{0x4c5270,0xdcecff},{0xc9cdec,0x0a3058},{0xa6aedb,0x0f3f70},{0x8fb4f4,0x40e0e8},{0x1238a8,0x06304c},{0x151a30,0xffffff},{0xb9c8f0,0x0d3c78},{0x1b6fae,0x14507e},{0x5b6394,0x050a14},{0x97a1d2,0x1d4c8a},{0x1c3f94,0xffffff},
        {0x7d88bf,0x2a5fa6},{0x8ea3ec,0x2a66b8},{0x2b4bb0,0x6ab8ff},{0xc8501e,0xff8a4c},{0xc93d3d,0x8f2a2a},{0x4a9a55,0x2f6e3a} };   // night: the MET display of Porto tower
    if (g_night) { for (auto &n : N) if (n[0] == c) { c = n[1]; break; } if (g_dim > 0) { unsigned o = 0; for (int s = 16; s >= 0; s -= 8) o |= (unsigned)(((c >> s) & 255) * (1 - g_dim) + ((0x092757 >> s) & 255) * g_dim) << s; c = o; } } return Color((BYTE)(255 * g_al), (BYTE)(c >> 16), (BYTE)(c >> 8), (BYTE)c);
}
static void rect(double x, double y, double w, double h, unsigned f, unsigned s = 0xFFFFFFFF, double r = 0, double sw = 1) {
    if (r > 0) { GraphicsPath p; const REAL d = (REAL)(2 * r), X = (REAL)x, Y = (REAL)y, R = (REAL)(x + w), B = (REAL)(y + h); p.AddArc(X, Y, d, d, 180, 90); p.AddArc(R - d, Y, d, d, 270, 90); p.AddArc(R - d, B - d, d, d, 0, 90); p.AddArc(X, B - d, d, d, 90, 90); p.CloseFigure(); if (f != 0xFFFFFFFF) { SolidBrush b(col(f)); G->FillPath(&b, &p); } if (s != 0xFFFFFFFF) { Pen n(col(s), (REAL)sw); G->DrawPath(&n, &p); } return; }
    if (f != 0xFFFFFFFF) { SolidBrush b(col(f)); G->FillRectangle(&b, (REAL)x, (REAL)y, (REAL)w, (REAL)h); } if (s != 0xFFFFFFFF) { Pen n(col(s), (REAL)sw); G->DrawRectangle(&n, (REAL)x, (REAL)y, (REAL)w, (REAL)h); }
}
static void grad(double x, double y, double w, double h, unsigned a, unsigned b, unsigned s = 0xFFFFFFFF, double r = 0) { LinearGradientBrush g(PointF(0, (REAL)y - 1), PointF(0, (REAL)(y + h) + 1), col(a), col(b)); if (r > 0) { GraphicsPath p; const REAL d = (REAL)(2 * r), X = (REAL)x, Y = (REAL)y, R = (REAL)(x + w), B = (REAL)(y + h); p.AddArc(X, Y, d, d, 180, 90); p.AddArc(R - d, Y, d, d, 270, 90); p.AddArc(R - d, B - d, d, d, 0, 90); p.AddArc(X, B - d, d, d, 90, 90); p.CloseFigure(); G->FillPath(&g, &p); if (s != 0xFFFFFFFF) { Pen n(col(s)); G->DrawPath(&n, &p); } } else { G->FillRectangle(&g, (REAL)x, (REAL)y, (REAL)w, (REAL)h); if (s != 0xFFFFFFFF) rect(x, y, w, h, 0xFFFFFFFF, s); } }
static FontFamily *g_ff; static double g_asc = 1.079;
static void fontInit() { static const wchar_t *F[] = { L"Segoe UI", L"Tahoma", L"Verdana", L"Arial" }; for (auto f : F) { FontFamily *x = new FontFamily(f); if (x->IsAvailable()) { g_ff = x; break; } delete x; } if (!g_ff) g_ff = FontFamily::GenericSansSerif()->Clone(); g_asc = (double)g_ff->GetCellAscent(FontStyleRegular) / g_ff->GetEmHeight(FontStyleRegular); }
static double textW(const Str &t, double z, bool bold = false) { Font f(g_ff, (REAL)z, bold ? FontStyleBold : FontStyleRegular, UnitPixel); StringFormat sf(StringFormat::GenericTypographic()); sf.SetFormatFlags(sf.GetFormatFlags() | StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces); RectF b; std::wstring w = wide(t); G->MeasureString(w.c_str(), (int)w.size(), &f, PointF(0, 0), &sf, &b); return b.Width; }
static void text(double x, double y, double z, unsigned c, const Str &t, int an = 0, bool bold = false) {   // an: 0 left, 1 middle, 2 right; y = baseline
    if (t.empty()) return; Font f(g_ff, (REAL)z, bold ? FontStyleBold : FontStyleRegular, UnitPixel); StringFormat sf(StringFormat::GenericTypographic()); sf.SetFormatFlags(sf.GetFormatFlags() | StringFormatFlagsNoWrap | StringFormatFlagsNoClip); sf.SetAlignment(an == 1 ? StringAlignmentCenter : an == 2 ? StringAlignmentFar : StringAlignmentNear); SolidBrush b(col(c)); std::wstring w = wide(t); G->DrawString(w.c_str(), (int)w.size(), &f, PointF((REAL)x, (REAL)(y - g_asc * z)), &sf, &b);
}
static void poly(std::initializer_list<PointF> p, unsigned c) { SolidBrush b(col(c)); std::vector<PointF> v(p); G->FillPolygon(&b, v.data(), (int)v.size()); }
static void line(double x1, double y1, double x2, double y2, unsigned c, double w) { Pen p(col(c), (REAL)w); G->DrawLine(&p, (REAL)x1, (REAL)y1, (REAL)x2, (REAL)y2); }
static void hit(double x, double y, double w, double h, const Str &id) { g_hit.push_back({ RectF((REAL)x, (REAL)y, (REAL)w, (REAL)h), id }); }
static void bx(double x, double y, double w, double h, const Str &t, char k = 0) { rect(x, y, w, h, 0xeef0fb, 0x8c96c4, 3, 1.5); text(x + w / 2, y + h / 2 + 10, 27, 0x1c2036, t, 1); if (k) text(x + w - 7, y + 13, 12, 0x5a6496, k == 'g' ? "\xC2\xB0" : "kt", 2); }
static Str PR(double v) { return g_hpa ? num(v, 1) : num(v * .02952998, 2); }
struct Comp { int h, x; }; static Comp comp(const Wind &w, const Str &r) { if (!w.ok || w.vrb) return { 0, 0 }; const double a = (w.d - apt(g_apt)->r.at(r).hdg) * RAD; return { (int)floor(w.s * cos(a) + .5), (int)floor(w.s * sin(a) + .5) }; }
static void rose(double cx, double cy, int kind, const Sens &z, bool act) {                   // the runway lies flat, end a on the left
    const double R = 140, R2 = 160; const float dm = g_dim; g_dim = 0; auto ang = [](double d) { return (d - RW.h) * RAD; }; { SolidBrush b(col(act ? 0xf7f7fc : 0xc3c8e4)); G->FillEllipse(&b, (REAL)(cx - R), (REAL)(cy - R), (REAL)(2 * R), (REAL)(2 * R)); } g_dim = dm > 0 ? .42f : 0;
    const bool v = z.ok && z.w.v0 >= 0; const int sp = v ? (z.w.v1 - z.w.v0 + 360) % 360 : 0; const float al = g_al;
    for (int d = 0; d < 360; d += 10) { const bool on = v && (d - z.w.v0 + 360) % 360 <= sp; g_al = on ? al : al * .8f; Pen p(col(on ? 0x2b3fd0 : 0x8fa6dc), 16); const REAL r = (REAL)(R + 12); G->DrawArc(&p, (REAL)cx - r, (REAL)cy - r, 2 * r, 2 * r, (REAL)(d - 4.1 - RW.h), 8.2f); } g_al = al;
    const double x0 = kind == 0 ? cx - .34 * R : cx - R + 4, x1 = kind == 2 ? cx + .34 * R : cx + R - 4; rect(x0, cy - 14, x1 - x0, 28, 0x4c4a63);
    if (kind != 1) { const double x = kind == 0 ? x0 - 28 : x1; rect(x - .5, cy - 14, 29, 28, 0x4c4a63); for (int i = 0; i < 3; i++) rect(x + 3, cy - 10 + i * 8, 22, 4, 0xd6d8ea); }
    const double n = ang(0); line(cx + 14 * cos(n), cy + 14 * sin(n), cx + (R2 - 2) * cos(n), cy + (R2 - 2) * sin(n), 0x4c5270, 1.6);
    if (z.ok && !z.w.vrb && z.w.s > 0) { GraphicsState st = G->Save(); G->TranslateTransform((REAL)cx, (REAL)cy); G->RotateTransform((REAL)(z.w.d - RW.h)); poly({ PointF((REAL)(.38 * R), 0), PointF((REAL)(.95 * R), (REAL)(-.12 * R)), PointF((REAL)(.95 * R), (REAL)(.12 * R)) }, 0x10131f); rect(R + 3, -10, 19, 20, 0x10131e); G->Restore(st); }
    else if (z.ok) text(cx, cy + 70, 30, 0x1c2036, z.w.vrb ? "VRB" : "CALM", 1); g_dim = dm;
}
static void panel(double x, double y, double w, const Str &t, int kind, const Sens &z, bool act, const Str &src) {
    const double cx = x + w / 2, bw = min(220.0, w * .3725); rect(x, y, w, 512, 0xa9b3e6, 0x8b95c9); if (act) grad(x, y, w, 42, 0x9dbcff, 0x6f95f0); else if (g_night) grad(x, y, w, 42, 0xb6bee6, 0x5b9dd9); else rect(x, y, w, 42, 0xb6bee6); g_dim = act ? 0 : .30f; text(cx, y + 30, 25, 0x22305e, t, 1); g_dim = act ? 0 : .66f;
    bx(x + 12, y + 52, bw, 34, !z.ok ? "" : z.w.vrb ? "VRB" : z.w.s ? pad(z.w.d, 3) : "000", 'g'); text(cx, y + 76, 19, 0x5a6496, "2", 1); bx(x + w - 12 - bw, y + 52, bw, 34, z.ok ? num(z.w.s) : "", 'u'); bx(x + 12, y + 94, bw, 32, z.ok && z.w.v0 >= 0 ? pad(z.w.v0, 3) + "V" + pad(z.w.v1, 3) : ""); text(cx, y + 117, 19, 0x5a6496, "VAR", 1); bx(x + w - 12 - bw, y + 94, bw, 32, z.ok && z.w.g ? "G" + num(z.w.g) : "");
    g_al = act ? 1 : .82f; rose(cx, y + 298, kind, z, act); g_al = 1; const bool in = g_ins && z.ok; bx(x + 12, y + 472, bw, 34, in ? z.id : "", 'g'); text(cx, y + 496, 19, 0x5a6496, in ? "INS" : "", 1); bx(x + w - 12 - bw, y + 472, bw, 34, in ? z.is : "", 'u'); g_dim = 0; text(cx, y + 534, 15, 0x424b7c, src, 1);
}
static void tabMain(const Metar &m, const Str &rw, double e) {
    wbase(m); const double pw = (W - 242 - 106 - 76) / 3, y1 = 160 + e * .15, y2 = e * .45, y3 = e * .7, y4 = e; Sens z[3]; double cx[3]; const Str src = m.t.empty() ? "METAR ---" : "EST   /   METAR " + m.t.substr(2) + "Z"; const Str nm[3] = { "RWY " + RW.a, "MID", "RWY " + RW.b };
    for (int j = 0; j < 3; j++) { z[j] = sens(j); const double x = 106 + j * (pw + 38); cx[j] = x + pw / 2; panel(x, y1, pw, nm[j], j, z[j], (j == 0 && rw == RW.a) || (j == 2 && rw == RW.b), src); }
    Str cl; if (!m.raw.empty()) { if (m.cavok || m.cld.empty()) cl = "NCD"; else { std::pair<Str, int> c = m.cld[0]; bool f = false; for (auto &q : m.cld) if (q.first != "FEW" && q.first != "SCT" && (!f || q.second < c.second)) { c = q; f = true; } cl = c.first + pad(c.second / 100, 3); } }
    const bool A = rw == RW.a; const double xr = W - 230, hw = rw.size() > 2 ? 46 : 33; rect(100, 788 + y2, xr - 100, 62, 0xc9cdec, 0xa6aedb); hit(100, 788 + y2, xr - 100, 62, "b:f"); for (int k = 0; k < 2; k++) { const double x = k ? xr - 130 : 110; bx(x, 752 + y2, 116, 34, cl); bx(x, 852 + y2, 116, 32, ""); }
    { const double x = A ? 179 : xr - 79; rect(x - hw, 793 + y2, hw * 2, 52, 0x8fb4f4); text(x, 834 + y2, 42, 0x1238a8, rw, 1); }
    if (g_night) for (int k = 0; k < 2; k++) for (int i = 0; i < 4; i++) rect(k ? xr - 40 : 110, 799 + y2 + i * 11, 30, 6, 0xffffff);      // the threshold marks, at both ends
    auto dim = [&](int j) { g_dim = (j == 0 && rw == RW.a) || (j == 2 && rw == RW.b) ? 0 : .6f; };
    if (g_cw && m.w.ok && !m.w.vrb) for (int j = 0; j < 3; j++) {                              // head (H) or tail (T) wind, and across (L / R)
        dim(j); const double x = cx[j] + (j == 0 ? 48 : j == 1 ? -2 : -52), y = y2; const Comp c = comp(z[j].w, rw); const bool t = (c.h >= 0) == A, q = (c.x >= 0) == A; const Str Hh = (c.h >= 0 ? "H" : "T") + pad(abs(c.h), 2), X = (c.x >= 0 ? "R" : "L") + pad(abs(c.x), 2);
        auto P = [](double a, double b) { return PointF((REAL)a, (REAL)b); }; if (t) poly({ P(x + 16, 818 + y), P(x + 48, 804 + y), P(x + 48, 832 + y) }, 0x151a30); else poly({ P(x + 48, 818 + y), P(x + 16, 804 + y), P(x + 16, 832 + y) }, 0x151a30); text(t ? x + 54 : x + 10, 827 + y, 25, 0x1c2036, Hh, t ? 0 : 2);
        if (q) poly({ P(x, 842 + y), P(x - 15, 869 + y), P(x + 15, 869 + y) }, 0x151a30); else poly({ P(x, 816 + y), P(x - 15, 789 + y), P(x + 15, 789 + y) }, 0x151a30); rect(x - 27, (q ? 874 : 754) + y, 54, 30, 0xb9c8f0, 0xFFFFFFFF, 3); text(x, (q ? 897 : 777) + y, 24, 0x1c2036, X, 1); }
    g_dim = 0; rect(94, 930 + y3, xr - 94, 62, 0xFFFFFFFF, 0x97a1d2); text(112, 968 + y3, 18, 0x4c5582, "RVR");
    for (int j = 0; j < 3; j++) { dim(j); const double x = cx[j] - (j == 0 ? 106 : j == 1 ? 86 : 66); const Str k = j == 0 ? RW.a : j == 2 ? RW.b : rw; Str v = m.vis < 0 ? "" : m.vis >= 1500 ? "ABV2000" : "----"; if (m.raw.empty()) v = ""; for (auto &r : m.rvr) if (r.r == k) v = (r.p == "P" ? "ABV" : r.p == "M" ? "BLW" : "") + num(r.v); rect(x, 938 + y3, 258, 46, 0xeef0fb, 0x8c96c4, 3, 1.5); text(x + 20, 958 + y3, 12, 0x5a6496, "m", 2); text(x + 248, 974 + y3, 36, 0x1c2036, v, 2); }
    for (int k = 0; k < 2; k++) { dim(k * 2); const double x = k ? W - 644 : 106; rect(x, 1086 + y4, 400, 76, 0xFFFFFFFF, 0x97a1d2); text(x + 200, 1116 + y4, 19, 0x5a6496, "RWY " + (k ? RW.b : RW.a), 1); text(x + 14, 1148 + y4, 18, 0x4c5582, "QFE"); rect(x + 100, 1124 + y4, 280, 32, 0xeef0fb, 0x8c96c4, 3, 1.5); if (m.q) text(x + 370, 1149 + y4, 27, 0x1c2036, PR(m.q - (k ? RW.eb : RW.ea) / 27.3), 2); }
    g_dim = 0;
}
static void tabHist() {
    const bool F = g_apt == "LPFR"; text(110, 196, 28, 0x1c2036, "Wind, last 24 hours"); text(110, 222, 18, 0x4c5582, F ? "Bars: METAR (kt).  Line: IPMA aerodrome station, 10 min mean." : "Bars: METAR (kt), darker = mean wind, lighter = gusts."); const double X = 130, w = W - 390, Y = 640, h = 360, n = nowS(); double mx = 20; for (auto &x : D.hist) if (x.w.ok) mx = max(mx, (double)max(x.w.s, x.w.g)); if (F) for (auto &i : D.ip) mx = max(mx, i.k); mx += 4;
    auto tx = [&](double t) { return X + w * (1 - (n - t) / 86400); }; auto ty = [&](double v) { return Y - v / mx * h; }; for (int v = 0; v <= mx; v += 5) { line(X, ty(v), X + w, ty(v), 0x7d88bf, 1); text(X - 32, ty(v) + 6, 17, 0x4c5582, num(v)); }
    if (D.histAp != g_apt) return; int i = 0; for (auto &x : D.hist) { const double t = mTime(x); if (!x.w.ok || n - t > 86400) continue; const double q = tx(t); if (x.w.g) rect(q - 7, ty(x.w.g), 14, Y - ty(x.w.g), 0x8ea3ec); rect(q - 7, ty(x.w.s), 14, Y - ty(x.w.s), 0x2b4bb0); if (i++ % 4 == 0) { text(q, Y + 24, 17, 0x4c5582, x.t.substr(2), 1); text(q, Y + 50, 18, 0x1c2036, x.w.vrb ? "VRB" : pad(x.w.d, 3), 1); } }
    if (F && D.ip.size() > 1) { std::vector<PointF> p; for (auto &q : D.ip) if (n - q.t < 86400) p.push_back(PointF((REAL)tx(q.t), (REAL)ty(q.k))); Pen pn(col(0xc8501e), 4); if (p.size() > 1) G->DrawLines(&pn, p.data(), (int)p.size()); }
    int k = 0; for (auto it = D.hist.rbegin(); it != D.hist.rend() && k < 9 && 748 + k * 44 < H - 20; ++it, k++) text(130, 748 + k * 44, 23, 0x1c2036, it->raw);
}
static void tabMet(const Metar &m) {
    double y = 200; Str at; for (const Str &a : atisOf(g_apt)) at += (at.empty() ? "" : "  ") + a; const Str T[3] = { "METAR", "TAF", "ATIS" }, V[3] = { m.raw.empty() ? "---" : m.raw, D.histAp == g_apt && !D.taf.empty() ? D.taf : "---", at.empty() ? "No ATIS for " + g_apt + " on the network" : at };
    for (int i = 0; i < 3; i++) { text(110, y, 26, 0x22305e, T[i], 0, true); Str l; const double mw = W - 230 - 130; Strs L; for (const Str &w : words(V[i])) { Str n = l.empty() ? w : l + " " + w; if (textW(n, 26) > mw) { L.push_back(l); l = w; } else l = n; } L.push_back(l); for (const Str &q : L) { y += 40; text(110, y, 26, 0x1c2036, q); } y += 70; }
}
static void btn(double x, double y, double w, double h, const Str &t, bool on, const Str &id, double z = 20) { if (on) rect(x, y, w, h, 0x5d7fe0, 0x7f8bc4, 4); else grad(x, y, w, h, 0xd3daf7, 0xa5b0e2, 0x7f8bc4, 4); text(x + w / 2, y + h / 2 + z * .36, z, on ? 0xffffff : 0x27305a, t, 1); hit(x, y, w, h, id); }
static void tabRwy(const Metar &m) {
    const Str man = cfg("rwy_" + g_apt); text(110, 200, 28, 0x1c2036, "Runway in use"); btn(110, 222, 300, 54, "AUTO", man.empty(), "r:", 25); text(440, 257, 22, 0x1c2036, "from EuroScope, the ATIS or the wind"); const auto &R = apt(g_apt)->r; const int n = (int)R.size(), rows = n > 12 ? (n + 1) / 2 : n; const double h = min(66.0, (H - 320) / max(1, rows)); const bool two = n > 12; int i = 0;
    for (auto &r : R) { const double x = i >= rows ? (W + 40) / 2 : 110, y = 296 + (i % rows) * h; btn(x, y, two ? 150 : 300, h - 10, "RWY " + r.first, man == r.first, "r:" + r.first, 25); if (m.w.ok) { const Comp c = comp(m.w, r.first); text(x + (two ? 165 : 330), y + h / 2 + 4, two ? 20 : 25, 0x1c2036, m.w.vrb ? "Variable " + num(m.w.s) + " kt" : Str(c.h >= 0 ? "Headwind " : "Tailwind ") + num(abs(c.h)) + " kt    Crosswind " + num(abs(c.x)) + " kt from the " + (c.x >= 0 ? "right" : "left")); } i++; }
}
static void tabLvo(const Metar &m) {                                                          // Faro: AIP LPFR AD 2.22 (RVR 800 m, ceiling 200 ft). Elsewhere: below 550 m or 200 ft
    const bool F = g_apt == "LPFR"; const Metar::V *rv = 0; for (auto &r : m.rvr) if (F ? r.r.substr(0, 2) == "28" : !rv || r.v < rv->v) rv = &r; const int mx = F ? 800 : 549; const bool l = !m.raw.empty() && ((rv ? rv->p != "P" && rv->v <= mx : m.vis <= mx) || m.ceil <= (F ? 200 : 199)); rect(110, 190, W - 360, 120, l ? 0xc93d3d : 0x4a9a55); text(110 + (W - 360) / 2, 266, 44, 0xffffff, m.raw.empty() ? "---" : l ? "LVO: low visibility conditions" : "LVO OFF", 1);
    Str rr; for (auto &r : m.rvr) rr += (rr.empty() ? "" : "   ") + Str("R") + r.r + " " + r.p + num(r.v); const Str L[4][2] = { { "Visibility", m.raw.empty() ? "" : m.vis >= 9999 ? "10 km or more" : num(m.vis) + " m" }, { "Ceiling", m.raw.empty() ? "" : m.ceil > 90000 ? "no ceiling" : num(m.ceil) + " ft" }, { "RVR", rr.empty() ? "not reported in METAR" : rr }, { "Limit used", F ? "RVR RWY 28 (or visibility) 800 m or less, ceiling 200 ft or less" : "RVR (or visibility) below 550 m, ceiling below 200 ft" } };
    for (int i = 0; i < 4; i++) { text(130, 390 + i * 60, 28, 0x1c2036, L[i][0]); text(430, 390 + i * 60, 28, 0x1c2036, L[i][1]); }
}
static void find() {                                                                          // airports by ICAO code or name
    g_res.clear(); Str q = up(g_q); if (q.size() < 2 || !g_db) return; auto add = [&](const char *p, const char *e) { Strs f = split(Str(p, e - p), '|'); if (f.size() > 1) g_res.push_back(f[0] + "|" + f[1]); };
    for (int pass = 0; pass < 2; pass++) for (const char *p = g_db, *end = g_db + g_dbN; p < end && g_res.size() < 8;) { const char *e = (const char *)memchr(p, '\n', end - p); if (!e) e = end; if (e - p > 6 && p[4] == '|') { bool m = false; if (!pass) m = q.size() <= 4 && !memcmp(p, q.data(), q.size()); else if (q.size() > 2) { const char *b = (const char *)memchr(p + 5, '|', e - p - 5); Str n = up(Str(p + 5, (b ? b : e) - p - 5)); m = n.find(q) != Str::npos && !(q.size() <= 4 && !memcmp(p, q.data(), q.size())); } if (m) add(p, e); } p = e + 1; }
}
static void picker() {
    { SolidBrush b(Color(150, 0, 0, 0)); G->FillRectangle(&b, 0.f, 0.f, (REAL)W, (REAL)H); } hit(0, 0, W, H, "p:x"); const double w = 640, x = (W - w) / 2, y = 130, h = 250 + max<size_t>(g_res.size(), g_q.size() > 1 ? 1 : 0) * 50 + 130; const bool nt = g_night; g_night = true; rect(x, y, w, h, 0xa9b3e6, 0x8c96c4, 8, 1.5); hit(x, y, w, h, "p:"); const Str mine = myApt(), fx = !g_arg.empty() ? g_arg : cfg("aptfix");
    btn(x + 24, y + 24, w - 48, 54, "Automatic: " + (mine.empty() ? Str("the airport where you are connected") : mine + ", where you are connected"), fx.empty(), "p:*", 21); text(x + 24, y + 122, 21, 0x1c2036, "Or choose one (ICAO code or name)"); rect(x + 24, y + 138, w - 48, 56, 0xeef0fb, g_fld ? 0x8c96c4 : 0x7f9cec, 4, g_fld ? 1.5 : 3); hit(x + 24, y + 138, w - 48, 56, "p:q"); const bool cur = GetTickCount() / 500 % 2; text(x + 38, y + 178, 30, 0x1c2036, g_q + (!g_fld && cur ? "|" : ""), 0, true); double v = y + 204;
    if (g_res.empty() && g_q.size() > 1) { text(x + 38, v + 34, 22, 0x5a6496, "Not found"); v += 50; } int i = 0; for (const Str &r : g_res) { Strs f = split(r, '|'); if (!i++) rect(x + 24, v + 2, w - 48, 46, 0x7f9cec, 0xFFFFFFFF, 4); text(x + 38, v + 34, 22, 0x1c2036, f[0], 0, true); text(x + 130, v + 34, 22, 0x1c2036, f[1]); hit(x + 24, v, w - 48, 50, "p:=" + f[0]); v += 50; }
    text(x + 24, v + 44, 17, 0x5a6496, "Without EuroScope: your VATSIM ID, so the program finds your position by"); text(x + 24, v + 66, 17, 0x5a6496, "itself. It is kept only in this computer."); rect(x + 24, v + 82, 220, 44, 0xeef0fb, g_fld ? 0x7f9cec : 0x8c96c4, 4, g_fld ? 3 : 1.5); hit(x + 24, v + 82, 220, 44, "p:c"); text(x + 38, v + 113, 24, 0x1c2036, g_cid + (g_fld && cur ? "|" : "")); btn(x + w - 144, v + 82, 120, 44, "OK", true, "p:o", 21); g_night = nt;
}
// ---------------------------------------------------------------- PISTA OCUPADA (RUNWAY OCCUPIED outside Portugal): over the whole display, as in the towers of the Azores.
// For a runway inspection (the follow me car looking for objects on the runway). Only by hand: button on the left, or the O key
static bool g_po = false;
static void glyphs(const char *p, double x, double y, double k, Color c) {                   // letters as curves (DejaVu Sans Bold): the same on every computer
    GraphicsPath g(FillModeWinding); double a = 0, b = 0; char m = 0; auto n = [&]() { while (*p == ' ') p++; char *e; const double v = strtod(p, &e); p = e; return v; }; auto P = [&](double u, double v) { return PointF((REAL)(x + u * k), (REAL)(y + v * k)); };
    while (*p) { if ((*p >= 'A' && *p <= 'Z')) m = *p++; else if (*p == ' ') { p++; continue; }
        if (m == 'Z') { g.CloseFigure(); continue; } if (m == 'M') { a = n(); b = n(); g.StartFigure(); m = 'L'; continue; } double u = a, v = b; if (m == 'H') u = n(); else if (m == 'V') v = n(); else if (m == 'L') { u = n(); v = n(); }
        else { const double q = n(), w = n(); u = n(); v = n(); g.AddBezier(P(a, b), P(a + (q - a) * 2 / 3, b + (w - b) * 2 / 3), P(u + (q - u) * 2 / 3, v + (w - v) * 2 / 3), P(u, v)); a = u; b = v; continue; } g.AddLine(P(a, b), P(u, v)); a = u; b = v; }
    SolidBrush s(c); G->FillPath(&s, &g);
}
static void poDraw(double e) {
    static const char *PT = "M92 -729H404Q543 -729 617 -667Q692 -605 692 -491Q692 -376 617 -315Q543 -253 404 -253H280V0H92ZM280 -593V-389H384Q438 -389 468 -416Q498 -442 498 -491Q498 -540 468 -566Q438 -593 384 -593ZM825 -729H1013V0H825ZM1704 -706V-552Q1644 -57"
        "9 1587 -592Q1530 -606 1479 -606Q1412 -606 1379 -587Q1347 -569 1347 -530Q1347 -500 1369 -484Q1391 -468 1448 -456L1528 -440Q1649 -416 1701 -366Q1752 -316 1752 -224Q1752 -104 1680 -45Q1609 14 1462 14Q1393 14 1323 1Q1253 -12 1183 -38V"
        "-197Q1253 -160 1318 -141Q1383 -122 1444 -122Q1505 -122 1538 -143Q1571 -163 1571 -201Q1571 -235 1549 -254Q1526 -272 1460 -287L1387 -303Q1278 -327 1227 -378Q1177 -429 1177 -516Q1177 -625 1247 -684Q1317 -742 1449 -742Q1509 -742 1573 "
        "-733Q1636 -724 1704 -706ZM1830 -729H2502V-587H2260V0H2072V-587H1830ZM3042 -133H2748L2701 0H2512L2782 -729H3006L3276 0H3087ZM2794 -268H2994L2895 -558ZM4054 -606Q3968 -606 3921 -542Q3874 -479 3874 -364Q3874 -249 3921 -186Q3968 -122 "
        "4054 -122Q4141 -122 4188 -186Q4235 -249 4235 -364Q4235 -479 4188 -542Q4141 -606 4054 -606ZM4054 -742Q4230 -742 4330 -642Q4429 -541 4429 -364Q4429 -187 4330 -86Q4230 14 4054 14Q3879 14 3779 -86Q3679 -187 3679 -364Q3679 -541 3779 -6"
        "42Q3879 -742 4054 -742ZM5149 -40Q5098 -13 5042 0Q4985 14 4924 14Q4742 14 4636 -88Q4529 -189 4529 -364Q4529 -539 4636 -640Q4742 -742 4924 -742Q4985 -742 5042 -729Q5098 -715 5149 -688V-537Q5097 -573 5046 -589Q4996 -606 4939 -606Q483"
        "9 -606 4781 -542Q4724 -477 4724 -364Q4724 -251 4781 -187Q4839 -122 4939 -122Q4996 -122 5046 -139Q5097 -155 5149 -191ZM5305 -729H5493V-292Q5493 -202 5523 -163Q5552 -124 5619 -124Q5687 -124 5716 -163Q5746 -202 5746 -292V-729H5934V-2"
        "92Q5934 -137 5856 -62Q5778 14 5619 14Q5460 14 5383 -62Q5305 -137 5305 -292ZM6117 -729H6429Q6568 -729 6643 -667Q6717 -605 6717 -491Q6717 -376 6643 -315Q6568 -253 6429 -253H6305V0H6117ZM6305 -593V-389H6409Q6464 -389 6494 -416Q6523 -"
        "442 6523 -491Q6523 -540 6494 -566Q6464 -593 6409 -593ZM7292 -133H6999L6952 0H6763L7033 -729H7257L7527 0H7338ZM7045 -268H7245L7146 -558ZM7812 -587V-142H7879Q7995 -142 8055 -199Q8116 -256 8116 -365Q8116 -474 8056 -530Q7995 -587 7879"
        " -587ZM7624 -729H7822Q7988 -729 8070 -705Q8151 -682 8209 -625Q8260 -576 8285 -511Q8310 -447 8310 -365Q8310 -283 8285 -218Q8260 -153 8209 -104Q8150 -47 8068 -24Q7986 0 7822 0H7624ZM8896 -133H8603L8556 0H8367L8637 -729H8861L9131 0H8"
        "942ZM8649 -268H8849L8750 -558Z", *EN = "M359 -406Q418 -406 444 -428Q469 -450 469 -500Q469 -550 444 -571Q418 -593 359 -593H280V-406ZM280 -276V0H92V-729H379Q523 -729 590 -681Q657 -632 657 -528Q657 -456 622 -409Q587 -363 517 -341Q556 -332 586 -301Q617 -270 648 -207L750 0H5"
        "50L461 -181Q434 -236 406 -256Q379 -276 333 -276ZM862 -729H1050V-292Q1050 -202 1079 -163Q1109 -124 1176 -124Q1243 -124 1273 -163Q1302 -202 1302 -292V-729H1490V-292Q1490 -137 1413 -62Q1335 14 1176 14Q1017 14 939 -62Q862 -137 862 -29"
        "2ZM1674 -729H1884L2149 -229V-729H2327V0H2117L1852 -500V0H1674ZM2449 -729H2629L2755 -199L2880 -729H3061L3186 -199L3312 -729H3491L3319 0H3102L2970 -554L2839 0H2622ZM4056 -133H3762L3716 0H3527L3797 -729H4021L4291 0H4102ZM3809 -268H40"
        "09L3909 -558ZM4286 -729H4492L4658 -469L4824 -729H5030L4752 -307V0H4564V-307ZM5793 -606Q5707 -606 5660 -542Q5612 -479 5612 -364Q5612 -249 5660 -186Q5707 -122 5793 -122Q5879 -122 5927 -186Q5974 -249 5974 -364Q5974 -479 5927 -542Q587"
        "9 -606 5793 -606ZM5793 -742Q5969 -742 6068 -642Q6168 -541 6168 -364Q6168 -187 6068 -86Q5969 14 5793 14Q5618 14 5518 -86Q5418 -187 5418 -364Q5418 -541 5518 -642Q5618 -742 5793 -742ZM6888 -40Q6836 -13 6780 0Q6724 14 6663 14Q6481 14 "
        "6375 -88Q6268 -189 6268 -364Q6268 -539 6375 -640Q6481 -742 6663 -742Q6724 -742 6780 -729Q6836 -715 6888 -688V-537Q6836 -573 6785 -589Q6734 -606 6678 -606Q6578 -606 6520 -542Q6462 -477 6462 -364Q6462 -251 6520 -187Q6578 -122 6678 -"
        "122Q6734 -122 6785 -139Q6836 -155 6888 -191ZM7622 -40Q7570 -13 7514 0Q7458 14 7397 14Q7215 14 7108 -88Q7002 -189 7002 -364Q7002 -539 7108 -640Q7215 -742 7397 -742Q7458 -742 7514 -729Q7570 -715 7622 -688V-537Q7570 -573 7519 -589Q74"
        "68 -606 7412 -606Q7312 -606 7254 -542Q7196 -477 7196 -364Q7196 -251 7254 -187Q7312 -122 7412 -122Q7468 -122 7519 -139Q7570 -155 7622 -191ZM7778 -729H7966V-292Q7966 -202 7995 -163Q8025 -124 8092 -124Q8159 -124 8189 -163Q8218 -202 8"
        "218 -292V-729H8406V-292Q8406 -137 8329 -62Q8251 14 8092 14Q7933 14 7855 -62Q7778 -137 7778 -292ZM8590 -729H8902Q9041 -729 9115 -667Q9190 -605 9190 -491Q9190 -376 9115 -315Q9041 -253 8902 -253H8778V0H8590ZM8778 -593V-389H8882Q8937 "
        "-389 8966 -416Q8996 -442 8996 -491Q8996 -540 8966 -566Q8937 -593 8882 -593ZM9323 -729H9511V0H9323ZM9695 -729H10202V-587H9883V-451H10183V-309H9883V-142H10213V0H9695ZM10566 -587V-142H10633Q10749 -142 10809 -199Q10870 -256 10870 -365"
        "Q10870 -474 10810 -530Q10749 -587 10633 -587ZM10378 -729H10576Q10742 -729 10823 -705Q10905 -682 10963 -625Q11014 -576 11039 -511Q11064 -447 11064 -365Q11064 -283 11039 -218Q11014 -153 10963 -104Q10904 -47 10822 -24Q10740 0 10576 0"
        "H10378Z"; const bool pt = g_apt.substr(0, 2) == "LP", on = g_po;
    if (on) {
        { SolidBrush v(g_night ? Color(150, 4, 14, 34) : Color(184, 255, 255, 255)); G->FillRectangle(&v, -1.f, -1.f, (REAL)(W + 2), (REAL)(H + 2)); }
        const double w = W * .70, adv = pt ? 9136 : 11116, k = w * .975 / adv, cap = 729 * k, h = cap * 1.46, x = (W - w) / 2, y = (H - h) / 2; { SolidBrush b(Color(238, 165, 35, 35)); G->FillRectangle(&b, (REAL)x, (REAL)y, (REAL)w, (REAL)h); }
        glyphs(pt ? PT : EN, x + (w - adv * k) / 2, y + (h + cap) / 2, k, Color(255, 255, 230, 60)); hit(x, y, w, h, "b:o");
    }
    const double y = 152 + e * .15 + 5 * 82 + 10; const unsigned ink = 0x20242c; auto b = [&](double yy, double h, bool d, const Str &t, const Str &u, const Str &id) {                      // a small grey button, always on top
        auto C = [](unsigned c) { return Color(255, (BYTE)(c >> 16), (BYTE)(c >> 8), (BYTE)c); }; const bool nt = g_night; g_night = false; SolidBrush f(C(d ? 0x5a6270 : nt ? 0x8e96a4 : 0xb4bac6)); G->FillRectangle(&f, 2.f, (REAL)yy, 86.f, (REAL)h); Pen p(C(d ? 0x30353e : 0x747b88), 1.5f); G->DrawRectangle(&p, 2.f, (REAL)yy, 86.f, (REAL)h);
        const unsigned c = d ? 0xffffff : ink; if (u.empty()) text(45, yy + h / 2 + 6, 17, c, t, 1); else { text(45, yy + h / 2 - 3, 16, c, t, 1); text(45, yy + h / 2 + 16, 16, c, u, 1); } g_night = nt; hit(2, yy, 86, h, id); };
    b(y, 50, on, pt ? "PISTA" : "RUNWAY", pt ? "OCUPADA" : "OCCUPIED", "b:o");
}
static void draw(HDC dc, int cw, int ch) {
    Lock l; Bitmap bmp(cw, ch, PixelFormat32bppPARGB); Graphics g(&bmp); G = &g; g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit); g.SetPixelOffsetMode(PixelOffsetModeHalf); S = min(cw / 1600.0, ch / 1200.0); W = cw / S; H = ch / S; g.ScaleTransform((REAL)S, (REAL)S); g_hit.clear();
    const double e = H - 1200, f = (W - 220) / 1380; const Metar &m = D.wx[g_apt]; const Str rw = rwSet(); rect(-1, -1, W + 2, H + 2, 0x9aa5dd);
    rect(0, 4, 238, 50, 0x1b6fae); text(18, 39, 29, 0xe6f4ff, g_apt + " MET", 0, true); poly({ PointF(206, 24), PointF(222, 24), PointF(214, 34) }, 0xe6f4ff); hit(0, 4, 238, 50, "b:a"); rect(246, 4, W - 460, 50, 0xeef0fb, 0x8c96c4, 3, 1.5); { Str r = m.raw.empty() ? "Waiting for METAR..." : m.raw; double z = 22; const double mw = W - 490; double t = textW(r, z); if (t > mw) z = max(13.0, z * mw / t); text(262, 37, z, 0x1c2036, r); } rect(W - 206, 0, 206, 54, 0x1b6fae); text(W - 103, 36, 20, 0xe6f4ff, D.net ? "VATSIM" : "NO DATA", 1);
    auto top = [&](double x, double w, const Str &k, const Str &t) { rect(x * f, 64, w * f, 62, 0xeef0fb, 0x8c96c4, 3, 1.5); text(x * f + 7, 80, 13, 0x4c5582, k); text((x + w) * f - 12, 112, 42, 0x14182c, t, 2); }; const bool hv = !m.raw.empty(); const bool pt = g_apt.substr(0, 2) == "LP";
    top(10, 140, "INFO", letter(g_apt)); top(168, 186, m.a.empty() ? "QNH hPa" : "ALT inHg", !m.a.empty() ? m.a : m.q ? num(m.q) : "----"); top(374, 150, "TL", !m.q || !pt ? "" : num(m.q >= 1050.4 ? 40 : m.q >= 1031.7 ? 45 : m.q >= 1013.3 ? 50 : m.q >= 995.1 ? 55 : m.q >= 977.2 ? 60 : m.q >= 959.5 ? 65 : 70)); { auto T = [](int v) { return (v < 0 ? "M" : "") + pad(abs(v), 2); }; top(540, 192, "T/DP", m.temp ? T(m.tt) + "/" + T(m.dp) : ""); } top(744, 182, "PRES WX", m.pw); { Str v = !hv ? "" : m.vis >= 9999 ? "10" : num(m.vis / 1000.0, 1); if (v.size() > 2 && v.substr(v.size() - 2) == ".0") v = v.substr(0, v.size() - 2); top(942, 100, "VIS", v); }
    rect(1068 * f, 64, 160 * f, 62, 0xeef0fb, 0x8c96c4, 3, 1.5); if (hv) text(1148 * f, 111, 42, 0x14182c, m.vmc ? "VMC" : "IMC", 1); rect(1230 * f, 64, 150 * f, 62, 0x5b6394); SYSTEMTIME t = utc(); rect(W - 200, 62, 192, 36, 0xeef0fb, 0x8c96c4, 3, 1.5); text(W - 104, 91, 31, 0x1c2036, pad(t.wHour, 2) + ":" + pad(t.wMinute, 2) + ":" + pad(t.wSecond, 2), 1); rect(W - 200, 100, 192, 26, 0xeef0fb, 0x8c96c4, 3, 1.5); text(W - 104, 120, 19, 0x1c2036, pad(t.wDay, 2) + "." + pad(t.wMonth, 2) + "." + num(t.wYear), 1);
    { static const char *N[] = { "MAIN", "HIST", "MET", "RWY", "LVO" }; for (int i = 0; i < 5; i++) { const bool on = g_tab == N[i]; const double y = 152 + e * .15 + i * 82; if (g_night && !on) grad(2, y, 86, 64, 0xd3daf7, 0xa5b0e2, 0x7f8bc4, 3); else rect(2, y, 86, 64, on ? 0x7f9cec : 0xc3cbf0, 0xa5afdf, 3); text(10, y + 40, 23, 0x27305a, N[i]); hit(2, y, 86, 64, Str("t:") + N[i]); } }
    if (g_tab == "HIST") tabHist(); else if (g_tab == "MET") tabMet(m); else if (g_tab == "RWY") tabRwy(m); else if (g_tab == "LVO") tabLvo(m); else tabMain(m, rw, e);
    const Pt *i = g_apt == "LPFR" && D.ip.size() ? &D.ip.back() : 0; if (i && nowS() - i->t > 7200) i = 0; const double x = W - 208, q = H / 1200, y5 = 160 + e * .15; Str qv; if (m.q) qv = PR(g_qfe ? m.q - apt(g_apt)->el / 27.3 : i && fabs(i->p - m.q) < 1.5 ? i->p : m.q); rect(x, y5, 204, 96, 0xa9b3e6, 0x8b95c9); grad(x, y5, 204, 30, 0x9dbcff, 0x6f95f0); text(x + 102, y5 + 22, 17, 0x1c3f94, g_qfe ? "QFE INSTANT" : "QNH INSTANT", 1); bx(x + 8, y5 + 44, 188, 38, qv); text(x + 192, y5 + 58, 12, 0x5a6496, g_hpa ? "hPa" : "inHg", 2);
    rect(x, y5 + 112, 204, 132, 0xa9b3e6, 0x8b95c9); grad(x, y5 + 112, 204, 30, 0x9dbcff, 0x6f95f0); text(x + 102, y5 + 134, 17, 0x1c3f94, "TEMP INSTANT", 1); text(x + 10, y5 + 184, 18, 0x4c5582, "T"); bx(x + 48, y5 + 154, 148, 36, i ? num(i->tt, 1) : m.temp ? num(m.tt) : ""); text(x + 10, y5 + 224, 18, 0x4c5582, "DP"); bx(x + 48, y5 + 198, 148, 36, m.temp ? num(m.dp) : "");
    { struct B { const char *k, *t; double y; bool on; } b[] = { { "t", "Tower", 560, true }, { "i", "Ins", 676, g_ins }, { "c", "CW", 792, g_cw }, { "n", g_night ? "Night" : "Normal", 890, g_night }, { "q", "QFE", 990, g_qfe }, { "u", "hPa/inHg", 1118, !g_hpa } }; for (auto &v : b) btn(W - 184, v.y * q, 150, 42, v.t, v.on, Str("b:") + v.k); }
    poDraw(e);
    if (g_full && GetTickCount() - g_msT < 3500 && g_msT) { rect(W - 206, 0, 206, 54, 0x1b6fae); static const char *I[3] = { "b:min", "b:win", "b:cls" }; for (int k = 0; k < 3; k++) { const double c = W - 172 + k * 69; hit(W - 206 + k * 69, 0, 68, 54, I[k]); if (k == 0) line(c - 10, 31, c + 10, 31, 0xe6f4ff, 2.4); else if (k == 1) { rect(c - 10, 20, 15, 15, 0xFFFFFFFF, 0xe6f4ff, 0, 2); line(c - 5, 16, c + 10, 16, 0xe6f4ff, 2); line(c + 10, 15, c + 10, 31, 0xe6f4ff, 2); } else { line(c - 9, 17, c + 9, 35, 0xe6f4ff, 2.4); line(c + 9, 17, c - 9, 35, 0xe6f4ff, 2.4); } } }
    if (g_pick) picker(); Graphics o(dc); o.DrawImage(&bmp, 0, 0, cw, ch); G = 0;
}

// ---------------------------------------------------------------- window
static void setTitle() { SetWindowTextW(g_w, (L"Airport Wind " + wide(g_apt)).c_str()); }
static void newApt(const Str &a) { { Lock l; g_apt = a; } cfgSet("apt", a); SetEvent(g_wake); setTitle(); InvalidateRect(g_w, 0, FALSE); }
static void savePos() { HMONITOR m = MonitorFromWindow(g_w, MONITOR_DEFAULTTONEAREST); MONITORINFOEXW i; i.cbSize = sizeof i; if (GetMonitorInfoW(m, &i)) { Str s; for (wchar_t *p = i.szDevice; *p; p++) s += (char)*p; cfgSet("screen", s); } if (!g_full && !IsIconic(g_w) && !IsZoomed(g_w)) { RECT r; GetWindowRect(g_w, &r); cfgSet("x", r.left); cfgSet("y", r.top); cfgSet("w", r.right - r.left); cfgSet("h", r.bottom - r.top); } }
static void fullScreen(bool on, HMONITOR mon = 0) {                                           // full: the whole screen where the window is, without borders
    if (!on || !g_full) savePos(); g_full = on; if (on) { MONITORINFO i = { sizeof i }; GetMonitorInfoW(mon ? mon : MonitorFromWindow(g_w, MONITOR_DEFAULTTONEAREST), &i); ShowWindow(g_w, SW_RESTORE); SetWindowLongW(g_w, GWL_STYLE, WS_POPUP | WS_VISIBLE | WS_MINIMIZEBOX | WS_SYSMENU); SetWindowPos(g_w, HWND_TOP, i.rcMonitor.left, i.rcMonitor.top, i.rcMonitor.right - i.rcMonitor.left, i.rcMonitor.bottom - i.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER); }
    else { MONITORINFO i = { sizeof i }; GetMonitorInfoW(MonitorFromWindow(g_w, MONITOR_DEFAULTTONEAREST), &i); const RECT &a = i.rcWork; int w = cfgI("w", (a.right - a.left) * 6 / 10), h = cfgI("h", (a.bottom - a.top) * 7 / 10), x = cfgI("x", a.left + (a.right - a.left - w) / 2), y = cfgI("y", a.top + (a.bottom - a.top - h) / 2); RECT r = { x, y, x + w, y + h }; if (!MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) { x = a.left + 60; y = a.top + 60; } SetWindowLongW(g_w, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE); SetWindowPos(g_w, 0, x, y, w, h, SWP_FRAMECHANGED | SWP_NOZORDER); }
    SetForegroundWindow(g_w); SetFocus(g_w); InvalidateRect(g_w, 0, FALSE);
}
static void pickOpen() { g_pick = true; g_q = ""; g_res.clear(); g_fld = 0; g_cid = cfg("cid"); }
static void pickClose() { Str c; for (char ch : g_cid) if (dig(ch)) c += ch; if (c != cfg("cid")) { cfgSet("cid", c); SetEvent(g_wake); } g_pick = false; }
static void choose(const Str &a) { if (a.empty()) { cfgSet("aptfix", ""); g_arg = ""; pickClose(); follow(); } else if (apt(a)) { g_arg = ""; cfgSet("aptfix", a); pickClose(); newApt(a); } }
static void click(const Str &id) {
    if (id.size() < 2) return; const Str a = id.substr(2); if (id[0] == 't') { g_tab = a; } else if (id[0] == 'r') { cfgSet("rwy_" + g_apt, a); }
    else if (id[0] == 'p') { if (a == "x" || a == "o") pickClose(); else if (a == "*") choose(""); else if (a == "q") g_fld = 0; else if (a == "c") g_fld = 1; else if (a.size() == 5) choose(a.substr(1)); }
    else if (a == "a") pickOpen(); else if (a == "f") cfgSet("flip_" + g_apt, !cfgI("flip_" + g_apt, 0)); else if (a == "n") cfgSet("night", g_night = !g_night); else if (a == "i") cfgSet("ins", g_ins = !g_ins); else if (a == "c") cfgSet("cw", g_cw = !g_cw); else if (a == "q") cfgSet("qfe", g_qfe = !g_qfe); else if (a == "u") cfgSet("hpa", g_hpa = !g_hpa); else if (a == "t") { g_tab = "MAIN"; cfgSet("rwy_" + g_apt, ""); } else if (a == "o") g_po = !g_po; else if (a == "min") ShowWindow(g_w, SW_MINIMIZE); else if (a == "win") fullScreen(false); else if (a == "cls") { PostMessageW(g_w, WM_CLOSE, 0, 0); return; }
    InvalidateRect(g_w, 0, FALSE);
}
static Str hitAt(int px, int py) { const REAL x = (REAL)(px / S), y = (REAL)(py / S); for (size_t i = g_hit.size(); i-- > 0;) if (g_hit[i].r.Contains(x, y)) return g_hit[i].id; return ""; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); RECT r; GetClientRect(h, &r); if (r.right > 0 && r.bottom > 0) draw(dc, r.right, r.bottom); EndPaint(h, &p); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_APP: { { Lock k; follow(); } InvalidateRect(h, 0, FALSE); return 0; }
    case WM_TIMER: { esRead(); { Lock k; follow(); } if (g_pick || w == 1) InvalidateRect(h, 0, FALSE); return 0; }
    case WM_SIZE: InvalidateRect(h, 0, FALSE); return 0;
    case WM_DISPLAYCHANGE: if (g_full && !IsIconic(h)) fullScreen(true); return 0;                // another resolution: fill the screen again
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize.x = 480; ((MINMAXINFO *)l)->ptMinTrackSize.y = 360; return 0;
    case WM_MOUSEMOVE: { const int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l); if (x != g_ms.x || y != g_ms.y) { const bool first = g_ms.x == -1 && g_ms.y == -1; g_ms.x = x; g_ms.y = y; if (!first) { const bool off = !g_msT || GetTickCount() - g_msT > 3500; g_msT = GetTickCount(); if (off && g_full) InvalidateRect(h, 0, FALSE); } } return 0; }
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); const Str i = hitAt(p.x, p.y); SetCursor(LoadCursorW(0, i.empty() || i == "p:" || i == "p:x" ? (LPCWSTR)IDC_ARROW : i == "p:q" || i == "p:c" ? (LPCWSTR)IDC_IBEAM : (LPCWSTR)IDC_HAND)); return TRUE; } break;
    case WM_LBUTTONDOWN: click(hitAt(GET_X_LPARAM(l), GET_Y_LPARAM(l))); return 0;
    case WM_LBUTTONDBLCLK: { const Str i = hitAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)); if (i.empty()) fullScreen(!g_full); else click(i); return 0; }
    case WM_CHAR: if (g_pick && w >= 32 && w < 127) { if (g_fld) { if (w >= '0' && w <= '9' && g_cid.size() < 8) g_cid += (char)w; } else if (g_q.size() < 24) { g_q += (char)w; find(); } InvalidateRect(h, 0, FALSE); } return 0;
    case WM_KEYDOWN:
        if (g_pick) { if (w == VK_ESCAPE) pickClose(); else if (w == VK_BACK) { Str &s = g_fld ? g_cid : g_q; if (s.size()) s.pop_back(); find(); } else if (w == VK_TAB) g_fld = !g_fld; else if (w == VK_RETURN) { if (!g_fld && g_res.size()) choose(g_res[0].substr(0, 4)); else pickClose(); } InvalidateRect(h, 0, FALSE); return 0; }
        if (w == VK_F11) fullScreen(!g_full); else if (w == VK_ESCAPE && g_full) fullScreen(false); else if (w == 'N') click("b:n"); else if (w == 'O') click("b:o"); else if (w == 'A') { pickOpen(); InvalidateRect(h, 0, FALSE); MSG q; PeekMessageW(&q, h, WM_CHAR, WM_CHAR, PM_REMOVE); } return 0;
    case WM_CLOSE: savePos(); DestroyWindow(h); return 0;
    case WM_DESTROY: g_quit = true; SetEvent(g_wake); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static BOOL CALLBACK monFind(HMONITOR m, HDC, RECT *, LPARAM p) { std::pair<Str, HMONITOR> *o = (std::pair<Str, HMONITOR> *)p; MONITORINFOEXW i; i.cbSize = sizeof i; if (GetMonitorInfoW(m, &i)) { Str s; for (wchar_t *q = i.szDevice; *q; q++) s += (char)*q; if (s == o->first) o->second = m; } return TRUE; }
int WINAPI wWinMain(HINSTANCE me, HINSTANCE, PWSTR, int) {
    InitializeCriticalSection(&g_cs); g_wake = CreateEventW(0, FALSE, FALSE, 0); wchar_t d[MAX_PATH]; if (SHGetFolderPathW(0, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, 0, 0, d) != S_OK) return 1; g_dir = std::wstring(d) + L"\\RadarTools"; CreateDirectoryW(g_dir.c_str(), 0); g_ini = g_dir + L"\\airport-wind.ini"; std::wstring shot;
    g_full = true; int n = 0, ww = 0, wh = 0; Str tab; PWSTR *a = CommandLineToArgvW(GetCommandLineW(), &n); for (int i = 1; i < n; i++) { Str s; for (wchar_t *p = a[i]; *p; p++) s += (char)*p; if (isIcao(up(s))) g_arg = up(s); else if (s == "--window") g_full = false; else if (s == "--test" && i + 1 < n) g_test = a[++i]; else if (s == "--shot" && i + 4 < n) { shot = a[++i]; ww = _wtoi(a[++i]); wh = _wtoi(a[++i]); for (wchar_t *p = a[++i]; *p; p++) tab += (char)*p; } }
    GdiplusStartupInput gi; ULONG_PTR gt; GdiplusStartup(&gt, &gi, 0); fontInit(); dbLoad(); g_night = cfgI("night", 1); g_ins = cfgI("ins", 1); g_cw = cfgI("cw", 1); g_qfe = cfgI("qfe", 0); g_hpa = cfgI("hpa", 1);
    Str s = !g_arg.empty() ? g_arg : !cfg("aptfix").empty() ? cfg("aptfix") : cfg("apt"); if (!apt(s)) s = "LPFR"; g_apt = s; esRead(); { Lock l; if (g_arg.empty() && cfg("aptfix").empty()) { Str m = myApt(); if (!m.empty() && apt(m)) g_apt = m; } }
    if (!shot.empty()) {                                                                      // --test folder --shot file.png width height TAB : a picture without a window (used to check the drawing)
        g_quit = false; HANDLE t = CreateThread(0, 0, netLoop, 0, 0, 0); Sleep(2500); g_quit = true; SetEvent(g_wake); WaitForSingleObject(t, 5000); if (tab == "DAY" || tab == "DAYPO") { g_night = false; g_po = tab == "DAYPO"; tab = "MAIN"; } if (tab == "NIGHT" || tab == "NIGHTPO") { g_night = true; g_po = tab == "NIGHTPO"; tab = "MAIN"; } if (tab == "PICK") { tab = "MAIN"; pickOpen(); g_q = "HEATH"; find(); } if (!tab.empty()) g_tab = tab;
        Bitmap b(ww, wh, PixelFormat32bppARGB); { Graphics g(&b); HDC dc = g.GetHDC(); draw(dc, ww, wh); g.ReleaseHDC(dc); } CLSID png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } }; b.Save(shot.c_str(), &png, 0); return 0; }
    WNDCLASSEXW c = { sizeof c }; c.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS; c.lpfnWndProc = proc; c.hInstance = me; c.hIcon = LoadIconW(me, MAKEINTRESOURCEW(1)); c.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW); c.lpszClassName = L"AirportWind"; RegisterClassExW(&c);
    std::pair<Str, HMONITOR> mo(cfg("screen"), (HMONITOR)0); EnumDisplayMonitors(0, 0, monFind, (LPARAM)&mo); if (!mo.second) { POINT p; GetCursorPos(&p); mo.second = MonitorFromPoint(p, MONITOR_DEFAULTTOPRIMARY); }   // the screen of the last time, or the one with the mouse
    MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(mo.second, &mi); g_w = CreateWindowExW(0, c.lpszClassName, L"Airport Wind", WS_OVERLAPPEDWINDOW, mi.rcWork.left + 60, mi.rcWork.top + 60, 960, 720, 0, 0, me, 0); setTitle(); const bool f = g_full; g_full = false; if (f) { g_full = true; fullScreen(true, mo.second); } else fullScreen(false); ShowWindow(g_w, SW_SHOW); SetForegroundWindow(g_w);
    HANDLE t = CreateThread(0, 0, netLoop, 0, 0, 0); SetTimer(g_w, 1, 1000, 0); if (g_arg.empty() && cfg("aptfix").empty() && cfg("apt").empty() && myApt().empty()) pickOpen();
    MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } WaitForSingleObject(t, 1500); return 0;
}

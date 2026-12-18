// ===== Botzone 适配层 =====
// 平台    : botzone.org.cn  Gomoku（freestyle，无禁手，15x15）
// 协议    : 单行 JSON 进 / 单行 JSON 出，每回合进程重启一次
// 坐标    : 平台 0-based (x,y)；引擎内部 1-based，双向 +/-1
// 回合语义: requests[i] 是第 i 回合平台给我的信息（对手落子，执黑首回合为 -1,-1）
//           responses[i] 是第 i 回合我给出的落子
// 注意    : 平台限制单核 / 1 秒 / 256MB，这里给搜索留 860ms（首回合 1600ms，平台放宽一倍）

#include <bits/stdc++.h>
#include "board.h"
#include "search.h"

using namespace std;

// ---------------- 极简 JSON 扫描（不依赖 jsoncpp，本地也能编译） ----------------

static string gIn;

// 从 p 起读一个整数（允许前导空白与负号），失败返回 -1000000
static int jsIntAt(const string& s, size_t& p) {
	while (p < s.size() && (unsigned char)s[p] <= ' ') p++;
	int sg = 1;
	if (p < s.size() && s[p] == '-') { sg = -1; p++; }
	long long v = 0;
	bool any = false;
	while (p < s.size() && isdigit((unsigned char)s[p])) {
		v = v * 10 + (s[p] - '0');
		p++;
		any = true;
	}
	return any ? (int)(sg * v) : -1000000;
}

// 处理 JSON 字符串转义（\uXXXX 直接跳过，我们只关心数字）
static string unescapeJson(const string& s) {
	string r;
	r.reserve(s.size());
	for (size_t i = 0; i < s.size(); i++) {
		if (s[i] == '\\' && i + 1 < s.size()) {
			char c = s[++i];
			if (c == 'n') r += '\n';
			else if (c == 't') r += '\t';
			else if (c == 'r') r += '\r';
			else if (c == 'u') i += 4;
			else r += c;
		} else {
			r += s[i];
		}
	}
	return r;
}

// 定位 "key" : [ ... ] 的区间 [b, e)，e 指向 ']' 之后
static bool findArray(const string& s, const string& key, size_t& b, size_t& e) {
	string pat = "\"" + key + "\"";
	size_t k = s.find(pat);
	if (k == string::npos) return false;
	size_t p = s.find('[', k);
	if (p == string::npos) return false;

	int depth = 0;
	bool inStr = false;
	for (size_t i = p; i < s.size(); i++) {
		char c = s[i];
		if (inStr) {
			if (c == '\\') i++;
			else if (c == '"') inStr = false;
			continue;
		}
		if (c == '"') { inStr = true; continue; }
		if (c == '[') depth++;
		else if (c == ']') {
			depth--;
			if (depth == 0) { b = p; e = i + 1; return true; }
		}
	}
	return false;
}

// 从数组区间提取所有 {x,y}；对象数组与 JSON 字符串数组两种写法都能吃
static vector<pair<int, int> > parseMoves(const string& s, size_t b, size_t e) {
	vector<pair<int, int> > out;
	size_t p = b + 1;
	while (p < e) {
		while (p < e && (s[p] == ',' || (unsigned char)s[p] <= ' ')) p++;
		if (p >= e) break;

		string seg;
		if (s[p] == '{') {
			size_t q = s.find('}', p);
			if (q == string::npos || q >= e) break;
			seg = s.substr(p, q - p + 1);
			p = q + 1;
		} else if (s[p] == '"') {
			size_t q = p + 1;
			string raw;
			while (q < e && s[q] != '"') {
				if (s[q] == '\\') {
					raw += s[q];
					q++;
					if (q < e) { raw += s[q]; q++; }
				} else {
					raw += s[q];
					q++;
				}
			}
			seg = unescapeJson(raw);
			p = q + 1;
		} else {
			p++;
			continue;
		}

		int x = -1000000, y = -1000000;
		size_t px = seg.find("\"x\"");
		if (px != string::npos) {
			size_t t = px + 3;
			if (t < seg.size() && seg[t] == ':') t++;
			x = jsIntAt(seg, t);
		}
		size_t py = seg.find("\"y\"");
		if (py != string::npos) {
			size_t t = py + 3;
			if (t < seg.size() && seg[t] == ':') t++;
			y = jsIntAt(seg, t);
		}
		if (x != -1000000 && y != -1000000) out.push_back(make_pair(x, y));
	}
	return out;
}

// ---------------- 兜底着法：找离中心最近的空点 ----------------

static int botFallbackMove() {
	int cx = (N + 1) / 2, cy = (N + 1) / 2;
	for (int r = 0; r <= N; r++) {
		for (int x = 1; x <= N; x++) {
			for (int y = 1; y <= N; y++) {
				if (abs(x - cx) <= r && abs(y - cy) <= r && !bd[x][y]) {
					return x * 100 + y;
				}
			}
		}
	}
	return cx * 100 + cy;
}

int main() {
	ios::sync_with_stdio(false);
	cin.tie(0);

	string line;
	if (!getline(cin, line)) return 0;

	gIn = line;

	vector<pair<int, int> > req, res;
	size_t b = 0, e = 0;
	if (findArray(gIn, "requests", b, e)) req = parseMoves(gIn, b, e);
	if (findArray(gIn, "responses", b, e)) res = parseMoves(gIn, b, e);

	// 重建局面：按回合交替落子，顺序正确时 pl 自然等于我方颜色
	clr();
	size_t n = res.size();
	for (size_t i = 0; i < n; i++) {
		if (i < req.size() && req[i].first >= 0 && req[i].second >= 0 &&
			req[i].first < N && req[i].second < N) {
			put(req[i].first + 1, req[i].second + 1);
		}
		if (res[i].first >= 0 && res[i].second >= 0 &&
			res[i].first < N && res[i].second < N) {
			put(res[i].first + 1, res[i].second + 1);
		}
	}
	// 对手最新一手（若存在）
	if (n < req.size()) {
		const pair<int, int>& m = req[n];
		if (m.first >= 0 && m.second >= 0 && m.first < N && m.second < N) {
			put(m.first + 1, m.second + 1);
		}
	}
	syncBBox();

	// 首回合平台放宽到 2 倍时间；其余回合给 800ms。
	// 平台限制是程序整体 1 秒（含进程启动 + JSON 解析），实测启动约 60ms，
	// 800ms 搜索 + 启动仍留 ~140ms 余量，避免单核虚拟机抖动导致超时判负。
	int timeMs = (n == 0) ? 1600 : 800;

	int sc = 0;
	int mv = searchBest(20, 100000000LL, timeMs, sc); //2026-12-16: 节点上限3M→1亿(首回合1600ms可能触顶)

	bool ok = (mv > 0) && (mv / 100 >= 1) && (mv / 100 <= N) &&
			  (mv % 100 >= 1) && (mv % 100 <= N) && !bd[mv / 100][mv % 100];
	if (!ok) mv = botFallbackMove();
	// 二次保护：万一兜底也落在有子上，再兜一次
	if (bd[mv / 100][mv % 100]) {
		for (int x = 1; x <= N && bd[mv / 100][mv % 100]; x++)
			for (int y = 1; y <= N; y++)
				if (!bd[x][y]) { mv = x * 100 + y; break; }
	}

	int ox = mv / 100 - 1;
	int oy = mv % 100 - 1;

	cout << "{\"response\":{\"x\":" << ox << ",\"y\":" << oy
		 << "},\"debug\":\"fallback=" << (ok ? 0 : 1)
		 << " depth=" << lastDepth
		 << " score=" << sc
		 << " ms=" << timeMs << "\"}" << endl;

	return 0;
}

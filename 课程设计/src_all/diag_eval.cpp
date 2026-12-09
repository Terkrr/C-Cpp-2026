// 诊断：某局面下每个候选点的"落子后 evScore 净变化"，看贴身点 vs 远点谁更受青睐
// 编译: g++ -O2 -std=c++11 -finput-charset=GBK src/board.cpp src/threat.cpp src/eval.cpp tools/diag_eval.cpp -o diag_eval.exe
#include <bits/stdc++.h>
#include "board.h"
#include "eval.h"
using namespace std;

struct Row { int x, y, cls, dist; long long d; };

static int nearDist(int x, int y, int c) {
	int best = 99;
	for (int a = 1; a <= N; a++) for (int b = 1; b <= N; b++)
		if (bd[a][b] == c) best = min(best, max(abs(a - x), abs(b - y)));
	return best;
}

static void run(const char* name, vector<pair<int,int> > black, vector<pair<int,int> > white) {
	clr();
	for (auto& p : black) bd[p.first][p.second] = 1;
	for (auto& p : white) bd[p.first][p.second] = 2;
	syncBBox();
	evRebuild();
	long long base = evaluate(0);

	vector<Row> rs;
	for (int x = 1; x <= N; x++) for (int y = 1; y <= N; y++) {
		if (bd[x][y]) continue;
		int cls = classifyPointPub(x, y, 1);
		int dist = nearDist(x, y, 1);
		bd[x][y] = 1;
		evOnPut(x, y);
		long long s = evaluate(0);
		bd[x][y] = 0;
		evOnUndo(x, y, 1);
		rs.push_back({x, y, cls, dist, s - base});
	}
	sort(rs.begin(), rs.end(), [](const Row& a, const Row& b) { return a.d > b.d; });

	printf("\n=== %s === base=%lld, 候选=%d ===\n", name, base, (int)rs.size());
	printf("排名  坐标   净增量  落点分类  距最近黑子\n");
	for (int i = 0; i < 15 && i < (int)rs.size(); i++) {
		Row& r = rs[i];
		printf("%2d   (%2d,%2d)  %8lld   EC_%d      %d\n", i+1, r.x, r.y, r.d, r.cls, r.dist);
	}
	// 贴身点（距离<=1）最好/最差
	long long bestNear = -(1LL<<60);
	int bx=0,by=0;
	long long bestFar = -(1LL<<60);
	int fx=0,fy=0;
	for (auto& r : rs) {
		if (r.dist <= 1 && r.d > bestNear) { bestNear = r.d; bx=r.x; by=r.y; }
		if (r.dist >= 3 && r.d > bestFar) { bestFar = r.d; fx=r.x; fy=r.y; }
	}
	printf("贴身(dist<=1)最高: (%d,%d) %lld | 远投(dist>=3)最高: (%d,%d) %lld\n",
		   bx, by, bestNear, fx, fy, bestFar);
	long long zero = 0;
	for (auto& r : rs) if (r.d == 0) zero++;
	printf("净增量=0 的点数: %lld / %d\n", zero, (int)rs.size());
}

int main() {
	// 用户描述的局面：黑两子连，白仅一子在旁
	run("黑(7,7)(8,7) 两连, 白(9,9)", {{7,7},{8,7}}, {{9,9}});
	run("黑(7,7)(7,8) 两连, 白(8,8)", {{7,7},{7,8}}, {{8,8}});
	run("黑(8,8) 单子, 白(7,7)", {{8,8}}, {{7,7}});
	return 0;
}

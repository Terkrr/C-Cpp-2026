#ifndef TT_H
#define TT_H
//置换表(Transposition Table)
//作用:同一局面经不同着法顺序到达时,避免重复搜索;同时为排序提供"上次最佳着法"
//这不是"换个方式记录局面",而是一个跨节点共享的全局缓存,需要解决:
//  1)分数视角:搜索里的分数是相对"当前行棋方"的,换手后同一局面分数符号相反 -> 靠 key 含行棋方解决
//  2)杀棋距离:WINV-ply 依赖 ply,同一局面在不同深度出现时数值不同 -> 存取时按 ply 校正
//  3)三种界限:EXACT(精确)/LOWER(下界,beta截断)/UPPER(上界,未超alpha)
//  4)深度单调:浅层结果不能覆盖深层结果
//  5)key 校验:只比索引不比 key 会把不同局面当同一局面,产生"幽灵着法"

extern unsigned long long ttKey; //当前局面哈希,由搜索内部增量维护
//Zobrist 随机数表(c=1黑 2白),暴露给搜索做 O(1) 增量更新,避免每次落子重算整盘
extern unsigned long long ttZtab[2][25][25];
extern unsigned long long ttZsideV;  //轮到黑
extern unsigned long long ttZsideV2; //轮到白

void ttInit(int mb);      //初始化(幂等);mb=表大小(MB)
void ttClear();           //清空
//2026-12-09: 老化一代(不逐条清表), 让上一手的搜索结论跨手复用。curGen 回绕回 1。
void ttAge();
void ttSyncKey();         //按当前 bd/pl 全盘重算 key(每次新搜索入口调用一次)
long long ttHits();
long long ttProbes();

//返回:命中且可直接采信 -> 分数;否则 NOVAL。best 在深度不足时也可能被回填(仅用于排序)
const int TT_NOVAL = -(1 << 30);
int ttProbe(unsigned long long key, int depth, int alpha, int beta, int ply, int& best);
//flag: 1=EXACT 2=LOWER 3=UPPER
void ttStore(unsigned long long key, int depth, int val, int flag, int best, int ply);

#endif

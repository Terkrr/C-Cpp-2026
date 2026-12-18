#ifndef SEARCH_H
#define SEARCH_H
#include"board.h"
#include<vector>
//迭代加深alpha-beta,嵌入VCF绝杀检测。返回最佳着法(编码x*100+y)
//score出参:黑方视角分(WINV=1000000附近=必胜)
int searchBest(int maxDep,long long maxNodes,int timeMs,int&score);
//2026-12-18: 兜底合法着法(超时/无着法/超时无返回落点时使用; 盘满返回0)
int fallbackMove();
extern long long sNodes; //搜索节点数,调试用
//根层降权点(白方反库用):这些点仍会被考虑,但排到最后。
//注意是"降权"不是"禁用"—— 启发式只能给搜索让路,不能代替搜索
extern std::vector<int> rootBan;
extern int lastDepth;    //上次searchBest完整搜完的层数(实力评估/报告用)
extern const int WINV;   //必胜分基数
#endif

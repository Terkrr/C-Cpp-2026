#ifndef VCF_H
#define VCF_H
#include"board.h"
#include"threat.h"
//c方是否存在连续冲四强制胜(活四/双四/四三/双三直接判胜)
//胜则winmv=第一手(编码x*100+y),否则winmv=0
//timeMs:0=只受节点上限约束(测试用);>0 时按时间提前放弃(超时按"未找到"返回)
bool vcfWin(int c,int&winmv,int timeMs=0);
//外部中止钩子:主搜索预算耗尽时让深层VCF立即退出,避免一步棋跑超时
extern bool (*vcfAbortHook)();
int winPoint(int c); //c的成五点,没有返回0
int blockPoint(int m,int c); //m点(已落c)冲四的唯一堵点;活四返回-1;死四返回0
int compoundWin(int m,int c); //m落c是否即时强制胜:双四/四三/双三
extern long long vcfNodes;
extern long long vcfNodeCap; //VCF节点上限(搜索内探测会临时调小) //搜索节点数,调试用
#endif

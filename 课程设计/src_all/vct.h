#ifndef VCT_H
#define VCT_H
#include"board.h"
#include"threat.h"
//c方是否存在连续活三/冲四强制胜(VCT)。胜则winmv=第一手(编码x*100+y)
//timeMs超时按未找到返回(可能漏长杀,VCF不受影响)
bool vctWin(int c,int timeMs,int&winmv);
extern long long vctNodes; //搜索节点数,调试用
#endif

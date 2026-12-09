#ifndef TSS_H
#define TSS_H
#include<vector>
#include"board.h"
#include"threat.h"

//2026-11-18: 复合威胁识别(完整TSS的第一块地基)
//现状问题: vct.cpp 的 vAtk 只把"一手造两个活三"当成普通 T_O3 候选,
//          必须递归 5 层才证得出杀; 对手反先一次链就断 -> 看见双杀却证不完。
//本文件把"一手棋同时造出的全部威胁 + 各自防守点"显式算出来,
//靠防守点是否重叠直接判定"对手能不能一手挡住"(= Allis 依赖问题的算法表达)。

#define TSS_MAXBLK 12	//单个威胁的防守点上限(活三最多4个,留余量)
#define TSS_MAXTH  4	//一手棋最多在4个方向造威胁

struct TssThreat{
	int dir;				//0..3 造出威胁的方向
	int type;				//T_FIVE/T_O4/T_F4/T_O3
	int blk[TSS_MAXBLK];	//能消除该威胁的空点(编码x*100+y)
	int nb;					//blk 有效个数; 成五/活四为0(无解)
};

//m(空点)落 att 后造出的全部威胁, 只收 <=maxType 的(默认 T_O3 以上)
//返回威胁个数(0..4)。调用前须 evRebuild 过, 且 m 必须是空点。
int tssThreatSet(int m,int att,TssThreat out[TSS_MAXTH],int maxType=T_O3);

//两个威胁之间是否存在"一个点同时挡住两者"
bool tssBlkOverlap(const TssThreat&a,const TssThreat&b);

//复合威胁判定(纯几何, 不检查对手反先):
// 0=无  1=双三且两防线不相交  2=四三且冲四堵点不在活三防线内  3=双四/活四/成五
int tssCompoundAt(int m,int att);

//防守方能一手造出冲四及以上的点数(反先手段数量)
int tssCounterFour(int att);

//调试: 把一手棋的威胁明细打到 stderr
void tssDump(int m,int att,const char*tag);
#endif

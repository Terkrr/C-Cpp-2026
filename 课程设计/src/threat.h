#ifndef THREAT_H
#define THREAT_H
#include<vector>
#include"board.h"
//威胁等级,数值越小越致命
enum{T_FIVE,T_O4,T_F4,T_O3,T_S3,T_O2,T_NONE};
struct RunInfo{int len,op;}; //连珠长度,两端通畅性(bit1左通 bit2右通)
//把(x,y)当成c子,方向d上的连珠情况(不真正落子)
RunInfo runAt(int x,int y,int d,int c);
//(x,y)落c在方向d上造出的威胁类型
int typeDir(int x,int y,int d,int c);
//(x,y)落c造出的最强威胁(四方向取最大)
int pointType(int x,int y,int c);
//(x,y)落c是否双威胁:0无 1双三 2双四(无禁手规则下都是准胜势)
int doubleType(int x,int y,int c);
//(x,y)八邻域是否有子:威胁点必紧贴某子,用作全盘扫描的廉价剪枝
bool nearStone(int x,int y);
//生成c所有威胁点,只收>=minType的,按威胁降序去重存入v,元素为(类型,点)
void genThreats(int c,int minType,std::vector<std::pair<int,int> >&v);
// ---- 增量模式码缓存(2026-10-31): 把 typeDir 的 11 格重新编码换成码上的加法 ----
void patRebuildAll();                  //全盘重建(evRebuild 每步调一次)
void patRebuildCell(int x,int y);      //单格重建(该格刚从被占变回空时)
void patShift(int x,int y,int c,int sign); //落子(+1)/撤子(-1)时更新过该点的空点码
//2026-11-25: 改为 inline(每节点约 80 次调用, 跨 TU 函数调用开销占搜索时间约一成)
extern unsigned char gPatTbl[59049]; //2026-12-16: 3^10 紧凑码(中心位恒空不编码)
extern unsigned short gCode[2][25][25][4];
extern int gP3Tbl[11]; //2026-12-15: 供 eval.cpp 合并循环用
inline int typeDirCached(int x,int y,int d,int c){ //空点单方向棋型: 查表 O(1)
	return gPatTbl[gCode[c-1][x][y][d]];
}
#endif

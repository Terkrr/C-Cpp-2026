#ifndef EVAL_H
#define EVAL_H
#include"board.h"
#include"threat.h"
//威胁分值(按threat.h的enum索引)
extern int SC[7];
//复合威胁额外加成:无禁手规则下双三/四三/双四都是准胜势
extern int SC_D3; //双三
extern int SC_43; //四三(冲四+活三)
extern int SC_D4; //双四
//单点(x,y)落c的价值:四方向最强棋型+复合威胁加成(不真正落子)
int pointVal(int x,int y,int c);
bool evIsDoubleThreat(int x,int y,int c); //2026-11-25: 空点是否双三/四三/双四(O(1))
//c方静态威胁总分(扫描邻域空点,重复计分天然体现成手数)
int evalSide(int c);
void evalFeatures(int c,int cnt[9]);
bool loadWeightsFile(const char*path);
extern int gW[9];
extern int gT[10][10];   //每点价值 = f(我方棋型, 对方棋型)
bool loadTableFile(const char*path);
int classifyPointPub(int x,int y,int c);
void evalPairCounts(int cnt[10][10]);   //0..8=棋型类, 9=无棋型
//---- 增量评估缓存(2026-10-30, 思路抄自 Rapfi: 落子只更新周围32格) ----
void evRebuild();            //全量重建(searchBest 开头每步调一次)
void evOnPut(int x,int y);   //bd[x][y] 已写入后调用
void evOnUndo(int x,int y,int c); //c=刚撤掉的棋子颜色(此时 bd 已清零, 必须由调用方给)  //bd[x][y] 已清零后调用

//2026-12-02: VCT 专用轻量增量更新(只维护 cellBest/cellT/evFiveCnt/码表), 必须成对调用
void evOnPutLite(int x,int y);
void evOnUndoLite(int x,int y,int c);
bool evReady();
void evInvalidate();  //2026-11-01: 外部直接改 bd 后调用, 强制退回全扫路径(防止读脏缓存)              //缓存是否有效
bool evSelfCheck();          //缓存 vs 全盘重算逐格比对(EVCHK=1 调试用)
bool evFastCheck();          //快速路径快照撤销后的全量自检(EVFASTCHK=1)
int winPointCache(int c);    //同 vcf.cpp 的 winPoint, 但读缓存

//2026-12-02: VCT 专用立即胜判定(成五/活四/双冲四), 单次扫描无分配; 返回该点或 0
int evImmediateWin(int c);
//2026-11-25: 一次扫描同时判双方成五点(静搜热路径, 省一遍全盘)
int evFivePointBoth(int my,int opp);
void genThreatsCache(int c,int minType,std::vector<std::pair<int,int> >&v);
//2026-11-25: 一次扫描同时拿双方威胁列表(静搜热路径, 省一次全盘遍历)
void genThreatsPairCache(int pl,int minT1,int minT2,
		std::vector<std::pair<int,int> >&v1,std::vector<std::pair<int,int> >&v2);
int evFivePointCount(int c); //c 的成五点个数(O(1), 增量维护)
bool evFivePointAt(int c,int x,int y); //(x,y) 是否是 c 的成五点(staged movegen 用) //c 的成五点个数(O(1), 增量维护)
bool evHasThreat(int c,int minType); //是否存在 <=minType 的威胁点(O(225) 整数比较)
int pointTypeCache(int x,int y,int c); //单点棋型(code与pointType同): O(1)查缓存, VCF内部用
//黑方绝对分评估(正=黑优)。注意: 搜索不用本函数(用 evalStm); EVALINC 只决定本函数
//走增量 O(1) 还是 evalSide 全量扫描, 对棋力无影响, 只影响工具/标定
int evaluate(int ply);
int evalStm(int stm,int ply);
//GUI菜单切进攻模式(1=进攻 0=标准);不调用=严格等价版本3
void evSetAggMode(int on);
#endif

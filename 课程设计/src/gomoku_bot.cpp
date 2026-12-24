// ===== 自动生成，请勿直接修改本文件 =====
// 生成器: botzone/amalgamate.cpp
// 来源  : src_all/*.h + src_all/*.cpp + src_all/main_botzone.cpp
// 目标  : Botzone Gomoku (freestyle / 无禁手 / 15x15)
// ======================================
#include <bits/stdc++.h>
using namespace std;

// ---------- src_all/board.h ----------
#ifndef BOARD_H
#define BOARD_H
const int N=15; //棋盘边长,老师要围棋盘改这一处就行
extern int bd[25][25]; //0空 1黑 2白,坐标1..N
extern int pl;
extern int gLastMove; //当前行棋方 1黑 2白
extern int dx[4],dy[4]; //四个方向:横 竖 撇 捺
extern int bx0,bx1,by0,by1; //所有棋子的包围框(空盘时 bx0>bx1)
bool legal(int x,int y);
void put(int x,int y);
void clr();
bool win(int x,int y); //(x,y)刚落子,是否连五(含长连)
//重算包围框:外层代码可能直接改bd(如库生成器),搜索入口调用一次即可
void syncBBox();
//取扫描范围=包围框外扩pad,并夹到棋盘内。
//全盘225点扫描曾占每节点开销的七成,局部化后同时间能多搜1-2层。
inline void scanRange(int&x0,int&x1,int&y0,int&y1,int pad){
	if(bx0>bx1){x0=1;x1=N;y0=1;y1=N;return;} //空盘:全盘
	x0=bx0-pad<1?1:bx0-pad;  x1=bx1+pad>N?N:bx1+pad;
	y0=by0-pad<1?1:by0-pad;  y1=by1+pad>N?N:by1+pad;
}
#endif

// ---------- src_all/nnue.h ----------
#ifndef NNUE_H
#define NNUE_H
//2026-12-10: Rapfi 架构 NNUE(mix6/basic-nostm/L=11) 推理, 只抄构架不抄代码
//权重格式: pytorch-nnue-trainer 导出的 .bin (header 20B + desc + map[4*3^11][48] + 标量)
bool nnueLoad(const char*path);      //载入权重, 成功返回 true(幂等)
bool nnueReady();                    //权重是否已载入
bool nnueOn();                       //环境变量 NNUE=1 时启用(默认关, 不影响原行为)
void nnueSetEnabled(int on);         //2026-12-18: 运行时强制开/关(-1=回到环境变量), 供GUI切换
void nnuePause(int on);               //2026-12-19: 暂停/恢复累加器更新(VCF/VCT不读评估, 省掉68MB表随机访问)
extern int gNnueLoadMs;              //载入耗时(毫秒), 诊断用
//stm 视角的 (win,lose,draw) 概率; 未载入返回 false
bool nnueValue(int stm,double out3[3]);
//stm 视角的评估分(与手工评估同量纲, 正=对 stm 有利)
int nnueEval(int stm);
//根节点 policy 头打分(每格一个值, 仅用于着法排序); 成功返回 true
bool nnuePolicyRoot(int stm,float out[]);
//---- 增量累加器 ----
void nnueReset(int stm);          //以当前棋盘重建两套累加器(搜索开始/棋盘跳变时调用)
void nnueUpdate(int x,int y,int color,int isPut);     //棋盘已改变(落子或撤子)后调用, 两套视角一起刷新
int  nnueEvalAcc(int stm);        //用累加器快速取评估分
bool nnueValueAcc(int stm,double out3[3]);
//调试: 导出 48 通道特征(按 4 方向平均并过激活后), out[c*225+idx]
void nnueFeature(int stm,short*out);
//调试: 导出 48 通道原始特征(单方向 d), 用于和 PyTorch 逐通道比对
void nnueFeatureDir(int stm,int d,short*out);
//调试: value 三输出(softmax 前)
bool nnueValueRaw(int stm,float out3[3]);
struct NnuePauseGuard{ NnuePauseGuard(){nnuePause(1);} ~NnuePauseGuard(){nnuePause(0);} }; //2026-12-19: RAII暂停NNUE累加器更新
#endif

// ---------- src_all/eval.h ----------
#ifndef EVAL_H
#define EVAL_H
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

// ---------- src_all/threat.h ----------
#ifndef THREAT_H
#define THREAT_H
#include<vector>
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

// ---------- src_all/tt.h ----------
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

// ---------- src_all/vcf.h ----------
#ifndef VCF_H
#define VCF_H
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

// ---------- src_all/vct.h ----------
#ifndef VCT_H
#define VCT_H
//c方是否存在连续活三/冲四强制胜(VCT)。胜则winmv=第一手(编码x*100+y)
//timeMs超时按未找到返回(可能漏长杀,VCF不受影响)
bool vctWin(int c,int timeMs,int&winmv);
extern long long vctNodes; //搜索节点数,调试用
#endif

// ---------- src_all/wbook.h ----------
#ifndef WBOOK_H
#define WBOOK_H
#include<vector>
//白方反库:黑库里每条记录是"黑方走子前局面 -> 黑方应手+引擎分"。
//白方落子后轮到黑走,此时 hashBoard() 恰好就是黑库的 key。
//所以白方可以事先枚举候选,落子->查库:命中且分数高 => 这步直接送黑进已知必胜线,剔除。
//这只用查表,几乎零开销,是白方档案里性价比最高的一层。
struct AntiBookStat{
	int cand;    //候选点数
	int banned;  //因命中黑库高分局被剔除的点数
	int bestSc;  //最终选中点的反库分
};
extern AntiBookStat antiStat;
#endif

// ---------- src_all/opening.h ----------
#ifndef OPENING_H
#define OPENING_H
#include<string>
//自验证强制杀开局库:Zobrist hash -> 黑方应手+验证分
//库文件纯文本:每行 "<hash> <move> <score>",#开头注释
//黑方走子前查询,命中直接走;未命中回退引擎搜索(此时库只是加速器,不背锅)
//入库条件(由生成器保证):该着法经引擎(VCF/VCT/alpha-beta)验证为有杀或分数>=阈值
struct OpeningBook{
	unsigned long long z[26][26][3]; //Zobrist随机表[点][色]
	void initZob();
	unsigned long long hashBoard()const; //当前局面hash(与行棋方无关,只看子)
	int query(int&score)const; //查库:命中返回move(编码x*100+y)并出参score,否则0
	void add(unsigned long long h,int mv,int score); //加条目(后加覆盖先加)
	bool load(const string&path);
	bool save(const string&path)const;
	//加载"着法序列"文本库(每行一条路线,"x,y x,y ..." 1-based坐标)。
	//对每条路线的每个前缀建立 hash->下一手, 同前缀多着法时取出现次数最多者。
	//append=true 时与已有条目合并, 且【已有条目优先】(先加载的库权重更高),
	//用于"黑必胜定式库优先, 连珠开局树补充"的分层加载。
	bool loadSequences(const string&path,bool append=false);
	int size()const{return (int)tb.size();}
	vector<pair<unsigned long long,pair<int,int> > >tb; //hash->(move,score)
};
extern OpeningBook OB;
#endif

// ---------- src_all/search.h ----------
#ifndef SEARCH_H
#define SEARCH_H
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

// ---------- src_all/board.cpp ----------
#include<bits/stdc++.h>
int bd[25][25];
int pl=1;
int gLastMove=0;
int bx0=N+1,bx1=0,by0=N+1,by1=0; //棋子包围框(空盘 bx0>bx1)
int dx[]={0,1,1,1},dy[]={1,0,1,-1};
bool win(int x,int y){
	int c=bd[x][y],cnt;
	for(int d=0;d<4;d++){
		cnt=1;
		for(int s=1;s<5;s++){
			int nx=x+dx[d]*s,ny=y+dy[d]*s;
			if(nx<1||nx>N||ny<1||ny>N||bd[nx][ny]!=c)break;
			cnt++;
		}
		for(int s=1;s<5;s++){
			int nx=x-dx[d]*s,ny=y-dy[d]*s;
			if(nx<1||nx>N||ny<1||ny>N||bd[nx][ny]!=c)break;
			cnt++;
		}
		if(cnt>=5)return 1;
	}
	return 0;
}
bool legal(int x,int y){return x>=1&&x<=N&&y>=1&&y<=N&&!bd[x][y];}
void put(int x,int y){
	bd[x][y]=pl;pl=3-pl;
	gLastMove=x*100+y;
	if(bx0>bx1){bx0=bx1=x;by0=by1=y;}          //首子
	else{if(x<bx0)bx0=x; if(x>bx1)bx1=x; if(y<by0)by0=y; if(y>by1)by1=y;}
}
void clr(){memset(bd,0,sizeof bd);pl=1;bx0=N+1;bx1=0;by0=N+1;by1=0;}
void syncBBox(){
	bx0=N+1;bx1=0;by0=N+1;by1=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(bd[x][y]){
		if(x<bx0)bx0=x; if(x>bx1)bx1=x; if(y<by0)by0=y; if(y>by1)by1=y;
	}
}

// ---------- src_all/eval.cpp ----------
#include<bits/stdc++.h>
#include<emmintrin.h> //2026-12-16 simdscan: SSE2 比较 cellBest 行
using namespace std;
enum{EC_FIVE,EC_O4,EC_F4,EC_D4,EC_43,EC_D3,EC_O3,EC_S3,EC_O2,EC_N}; //2026-11-25: 上移至此处, 使 initSC 可直接用 EC_* 从 gW 派生
int SC[7];
//无禁手加成权重(2026-10-26 版):黑棋武器库含双三/双四/长连(连珠禁手规则里的
//"禁手点"对无禁手规则全是杀器,人类连珠定式对黑是"带镣铐解法")。权重关系经过
//标定流水线验证(见 EVAL_CALIB.md),默认值为标定前手工值,可用 EVALW 环境变量覆盖。
//2026-11-25: 改由 initSC 从 gW 派生。原手填 30000/60000/200000 与 gW 量纲不匹配,
//使所有 "pointVal>=SC_D3" 的判定恒为假, 相关分支从未生效过。
int SC_D3=0; //双三:两路活三,对手只能堵一路
int SC_43=0; //四三:冲四逼挡后活三成,硬杀
int SC_D4=0; //双四:两条冲四必成其一,几乎必胜
static bool scInit=0;
static void initTable();  //前向声明: 定义在下方
void initSC(){
	if(scInit)return;
	//权重可从外部文件加载(标定流水线), 未指定时用上面的默认值
	const char*wp=getenv("EVALW");
	if(wp&&*wp)loadWeightsFile(wp);
	//2026-11-25: SC 必须在 EVALW 覆盖 gW 之后再派生, 否则外部权重文件不生效
	//2026-11-25: 一律从拟合权重 gW 派生。原先这里是手填"工整值"
	//(1000000/300000/10000/9000/600/300), 与 11-18 Rapfi 拟合的 gW 差 60 倍,
	//两套尺子并存使 initComb 与主评估口径不一致(旧 evalSideLine 已删)。
	SC[T_FIVE]=gW[EC_FIVE];
	SC[T_O4]  =gW[EC_O4];
	SC[T_F4]  =gW[EC_F4];
	SC[T_O3]  =gW[EC_O3];
	SC[T_S3]  =gW[EC_S3];
	SC[T_O2]  =gW[EC_O2];
	SC[T_NONE]=0;
	SC_D3=gW[EC_D3];SC_43=gW[EC_43];SC_D4=gW[EC_D4];
	initTable();
	const char*tp=getenv("EVALT");
	if(tp&&*tp)loadTableFile(tp);
	scInit=1;
}
static bool hasNear(int x,int y); //前向声明: 定义在文件下方
// ============ 9 类组合棋型 + 可标定权重 (2026-10-29) ============
// 思路: 把一个空点归到 9 类中的一类, 全盘只统计"每类有多少个点",
// 局面分 = 简单加权和 sum(cnt[k]*W[k])。好处:
//   1) 权重变成可标定参数(代替散落的 if-else 分)
//   2) 走子用的 pointVal 和评估用同一张表, "我方好点"+"挡对方好点"统一
// 默认权重 = 重构前的启发分, 保证行为与重构前一致。
//2026-11-04:回滚低阶权重(S3/O2)。归零会让172/221个空点净增量为0,候选集被整体过滤空,开局退化成depth=0兜底。
//恢复版本1基线;下废棋属评估口径问题,留给评估规则重构解决。
//2026-11-18:Rapfi监督拟合权重(闭式最小二乘,labels2 2500样本);
//测试集R2 0.277 vs 原默认0.195; 空盘随机尺50局 32:18(EVALW对照)
int gW[9]={17345,6898,2433,3692,11906,2785,1677,398,300};
//2026-11-04:Rapfi pcode 组合表:四方向棋型不压扁,直接拼索引查表;
//ctx0=行棋方 ctx1=对手方;双三/四三/双四是表里独立项,不再靠 if-else 补丁。
static int gComb[2][2401];
static bool combInit=false;
static inline int combIdx(int a,int b,int c,int d){return a*343+b*49+c*7+d;}
static void initComb(){
	if(combInit)return;combInit=true;
	for(int a=0;a<7;a++)for(int b=0;b<7;b++)for(int c=0;c<7;c++)for(int d=0;d<7;d++){
		int q[4]={a,b,c,d};sort(q,q+4);
		long long s=0;int nf=0,ns=0;
		for(int i=0;i<4;i++){
			s+=SC[q[i]];
			if(q[i]<=T_F4)nf++;
			if(q[i]<=T_O3)ns++;
		}
		long long bonus=0;
		if(ns>=2)bonus+=(long long)gW[EC_D3]*(ns-1);
		if(nf>=2)bonus+=(long long)gW[EC_D4]*(nf-1);
		if(nf&&ns>nf)bonus+=gW[EC_43];
		int id=a*343+b*49+c*7+d;
		long long va=s+bonus,vb=s+bonus/2;
		if(va>400000)va=400000;
		if(vb>400000)vb=400000;
		gComb[0][id]=(int)va;gComb[1][id]=(int)vb;
	}
}
//2026-11-04:攻防系数/先手/连接度/中心。(2026-11-11 起默认已非全关,见下方注释;PROFILE=base 才是全归零的版本3)
//2026-11-11:原AGG是gDef=200(对手软威胁打2折)+tempo=1200,过头了:用户实战能赢进攻模式,
//且探针显示AGG天元应招比默认更散、自评更差。改为温和偏攻 gDef=750/tempo=250/link=250。
//MODE=AGG 或 PROFILE=agg 开进攻模式:软潜力防守打75折,硬威胁防守满分
//PROFILE=base 退回纯版本3行为(全部新项归零),用于A/B对照
//2026-11-11:默认攻防从 1000/1000 调到 1100/900(温和偏攻 10%)。
//依据:Botzone 实战 v4 vs Whisper6 0:2,棋谱显示我方 14 手平均两两间距 3.47 vs 敌方 2.10,
//典型手如第9手(5,7)是纯挡人,改成 1100/900 后同局面改走(9,7)且评分 700->30050。
//仍保留 PROFILE=base 为 1000/1000 作固定对照尺子。
//2026-11-11:LINK 连接度默认 150。依据:真实败局局面扫描显示到最近己方子 1.64->1.55、
//"贴对手多于贴自己"的被动倾向被扭转;自对弈 30:20 -> 33:17;Rapfi 50ms 档撑住手数中位 29.5->31.5。
//CENTER 中心度实测完全无效(落点不变),保持 0。
static int gAtk=1100,gDef=900,gTempo=0,gLink=150,gCenter=0;
static bool cfgInit=false;
static void initCfg(){
	if(cfgInit)return;cfgInit=true;
	const char*p=getenv("PROFILE"),*m=getenv("MODE");
	int agg=(m&&(strcmp(m,"AGG")==0||atoi(m)==1))||(p&&strcmp(p,"agg")==0);
#ifdef AGG_MODE
	agg=1;  //forced aggressive build
#endif
	if(agg){gAtk=1120;gDef=750;gTempo=250;gLink=250;gCenter=0;}
	if(p&&strcmp(p,"base")==0){gAtk=1000;gDef=1000;gTempo=0;gLink=0;gCenter=0;}
	const char*e;
	if((e=getenv("ATK")))gAtk=atoi(e);
	if((e=getenv("DEF")))gDef=atoi(e);
	if((e=getenv("TEMPO")))gTempo=atoi(e);
	if((e=getenv("LINK")))gLink=atoi(e);
	if((e=getenv("CENTER")))gCenter=atoi(e);
}
//2026-11-05:GUI菜单切风格,直接改系数,不依赖环境变量与initCfg首次调用时机
void evSetAggMode(int on){
	initCfg();
	if(on){gAtk=1120;gDef=750;gTempo=250;gLink=250;gCenter=0;}
	else{gAtk=1100;gDef=900;gTempo=0;gLink=150;gCenter=0;}
}
static long long evHi[3],evLo[3],evHiCnt[3],evLink[3],evCtr[3];
static long long cmbA[3],cmbB[3];
static inline int linkAt(int x,int y,int c){
	int n=0;
	for(int ax=-1;ax<=1;ax++)for(int ay=-1;ay<=1;ay++){
		if(!ax&&!ay)continue;
		int nx=x+ax,ny=y+ay;
		if(nx<1||nx>N||ny<1||ny>N)continue;
		if(bd[nx][ny]==c)n++;
	}
	return n;
}
static inline int linkPrev(int x,int y,int c){
	static const int d[4][2]={{-1,-1},{-1,0},{-1,1},{0,-1}};
	int n=0;
	for(int i=0;i<4;i++){
		int nx=x+d[i][0],ny=y+d[i][1];
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny]==c)n++;
	}
	return n;
}
static inline int ctrAt(int x,int y){return 14-abs(x-8)-abs(y-8);}
static void rebuildShape(){
	evLink[1]=evLink[2]=evCtr[1]=evCtr[2]=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int c=bd[x][y];if(!c)continue;
		evLink[c]+=linkPrev(x,y,c);
		evCtr[c]+=ctrAt(x,y);
	}
}


static int classifyPoint(int x,int y,int c){
	int best=T_NONE,f4=0,o3=0;
	for(int d=0;d<4;d++){
		int t=typeDir(x,y,d,c);
		if(t<best)best=t;              //enum 越小越强
		if(t==T_O4||t==T_F4)f4++;
		if(t==T_O3)o3++;
	}
	if(best==T_NONE)return EC_N;
	if(best<=T_O4)return best==T_FIVE?EC_FIVE:EC_O4;
	if(f4>=2)return EC_D4;             //双四
	if(f4&&o3)return EC_43;            //四三
	if(o3>=2)return EC_D3;             //双三
	if(best==T_F4)return EC_F4;
	if(best==T_O3)return EC_O3;
	if(best==T_S3)return EC_S3;
	return EC_O2;
}
int classifyPointPub(int x,int y,int c){return classifyPoint(x,y,c);}
//统计全部空点 (我方类,对方类) 的分布, 供标定流水线使用
void evalPairCounts(int cnt[10][10]){
	for(int i=0;i<10;i++)for(int j=0;j<10;j++)cnt[i][j]=0;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!hasNear(x,y))continue;
		cnt[classifyPoint(x,y,1)][classifyPoint(x,y,2)]++;
	}
}
// ---- 二维表: 每格分值 = f(我方棋型, 对方棋型) ----
// 为什么需要这张表: 一维权重表表达不了"我的活三被对方的冲四牵制时一文不值"。
// Rapfi 用的就是这种"每格 f(自己 pattern4, 对方 pattern4)"的二元表, 结构相同。
// 默认 gT[i][j]=gW[i], 此时二维表退化为一维表(零路径), 标定后为全二维表。
int gT[10][10];
int gTableMode=0;   //0=退化(一维, 快路径)  1=启用二维表(含攻防交叉, 慢一点)
static bool tInit=false;
static void initTable(){
	for(int i=0;i<10;i++)for(int j=0;j<10;j++)gT[i][j]=(i<9?gW[i]:0);
	tInit=true;
}
//从文件读 10x10 表(行优先), 未覆盖的项保留默认
bool loadTableFile(const char*path){
	FILE*f=fopen(path,"r");
	if(!f)return false;
	if(!tInit)initTable();
	int v,n=0;
	while(n<100&&fscanf(f,"%d",&v)==1){gT[n/10][n%10]=v;n++;}
	fclose(f);
	if(n==100)gTableMode=1;
	return n==100;
}

//统计方式: 每侧"可下空点"按其最强棋型和组合归类, 逐点累加。
//旧实现直接把空点累加 pointVal: 同一个点同时属于我方活三和对方活三时,
//两个点都各算一遍, 分类统计可避免重复(校准用, 不在搜索热路径)。
void evalFeatures(int c,int cnt[9]){
	for(int k=0;k<9;k++)cnt[k]=0;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!hasNear(x,y))continue;
		int k=classifyPoint(x,y,c);
		if(k<EC_N)cnt[k]++;
	}
}
//格式: 9 个权重(顺序: 五/O4/F4/双四/四三/双三/O3/S3/O2)
bool loadWeightsFile(const char*path){
	FILE*f=fopen(path,"r");
	if(!f)return false;
	int w[9];int n=0;
	while(n<9&&fscanf(f,"%d",&w[n])==1)n++;
	fclose(f);
	if(n<9)return false;
	for(int k=0;k<9;k++)gW[k]=w[k];
	return true;
}

// ============ 增量评估缓存 (2026-10-30, 思路抄自 Rapfi) ============
// 每个空格缓存: [双方各4方向的棋型码] + [单方向最强棋型 pointType] + [组合类别]
// 落子只影响"过该点的 4 条线上距离<=4 的格子"(最多 32 格), 且每格只需重算 1 个方向
// 的棋型码(其余 3 个方向缓存仍然有效)。全盘分值 = 运行总和, evaluate() 从
// O(全盘扫描~上千次 typeDir) 降为 O(1)。数学上与"每步全量重算"完全等价:
//   - 距离可达性: 落子 P 改变 Q 的 typeDir(Q,d,c) 当且仅当 Q 在 P 的 d 方向
//     |偏移|<=5(Q 与 P 之间的棋子全是 c 时 len 才会变, len>=5 已饱和为 T_FIVE)
//   - 其余 3 个方向的线不经过 P, 缓存不变
// EVCHK=1 时每次搜索结束做全量自检(缓存 vs 重算), 保证增量不错位。

//2026-11-04:计分对象改为"已成型连线"(PROFILE=threat),空点假想潜力不再计分。
//每条线只从段头计一次,按段长与两端通透查表;增量只重算经过落子点的4条线。
static long long segLineV[4][25][25][3];
static long long segScore[3];
static bool segValid=false;
static bool segMode(){
	static bool v=[](){const char*p=getenv("PROFILE");return p&&strcmp(p,"threat")==0;}();
	return v;
}
static bool fullMode(){
	static bool v=[](){const char*p=getenv("PROFILE");return p&&strcmp(p,"full")==0;}();
	return v;
}
//2026-11-07:默认档不读 segScore/cmbA/cmbB,跳过其增量维护(严格等价)。
//有读者的条件:threat/full 档需要 seg;full 档需要 comb;EVCHK 自检两者都要。
static bool needSeg(){
	static bool v=[](){
		const char*p=getenv("PROFILE");
		bool r=p&&(strcmp(p,"threat")==0||strcmp(p,"full")==0);
		return r||getenv("EVCHK")!=NULL;
	}();
	return v;
}
static bool needComb(){
	static bool v=[](){
		const char*p=getenv("PROFILE");
		bool r=p&&strcmp(p,"full")==0;
		return r||getenv("EVCHK")!=NULL;
	}();
	return v;
}
static inline int segVal(int len,int op){
	if(len>=5)return 1000000;
	static const int T[4][4]={
		{0,8,8,20},
		{0,60,60,300},
		{0,600,600,9000},
		{0,10000,10000,300000}
	};
	return T[len-1][op];
}
static void segCalcLine(int sx,int sy,int d,long long&r1,long long&r2){
	r1=r2=0;
	int a[20],n=0,x=sx,y=sy;
	while(x>=1&&x<=N&&y>=1&&y<=N){a[n++]=bd[x][y];x+=dx[d];y+=dy[d];}
	for(int i=0;i<n;){
		int c=a[i];
		if(!c){i++;continue;}
		int j=i;while(j<n&&a[j]==c)j++;
		int op=0;
		if(i>0&&a[i-1]==0)op|=1;
		if(j<n&&a[j]==0)op|=2;
		int v=segVal(j-i,op);
		if(c==1)r1+=v;else r2+=v;
		i=j;
	}
}
static inline void segHead(int x,int y,int d,int&sx,int&sy){
	sx=x;sy=y;
	while(1){
		int nx=sx-dx[d],ny=sy-dy[d];
		if(nx<1||nx>N||ny<1||ny>N)break;
		sx=nx;sy=ny;
	}
}
static void segRebuild(){
	if(!needSeg())return; //无读者:保持 segValid=false,segTouch 自动早退
	segScore[1]=segScore[2]=0;
	for(int d=0;d<4;d++)for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int px=x-dx[d],py=y-dy[d];
		if(px>=1&&px<=N&&py>=1&&py<=N)continue;
		long long r1,r2;segCalcLine(x,y,d,r1,r2);
		segLineV[d][x][y][1]=r1;segLineV[d][x][y][2]=r2;
		segScore[1]+=r1;segScore[2]+=r2;
	}
	segValid=true;
}
static void segTouch(int x,int y){
	if(!segValid)return;
	for(int d=0;d<4;d++){
		int sx,sy;segHead(x,y,d,sx,sy);
		long long r1,r2;segCalcLine(sx,sy,d,r1,r2);
		segScore[1]+=r1-segLineV[d][sx][sy][1];
		segScore[2]+=r2-segLineV[d][sx][sy][2];
		segLineV[d][sx][sy][1]=r1;segLineV[d][sx][sy][2]=r2;
	}
}
static bool segSelfCheck(){
	if(!segValid)return true;
	long long s1=0,s2=0;
	for(int d=0;d<4;d++)for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int px=x-dx[d],py=y-dy[d];
		if(px>=1&&px<=N&&py>=1&&py<=N)continue;
		long long r1,r2;segCalcLine(x,y,d,r1,r2);
		if(r1!=segLineV[d][x][y][1]||r2!=segLineV[d][x][y][2])return false;
		s1+=r1;s2+=r2;
	}
	return s1==segScore[1]&&s2==segScore[2];
}

static unsigned char cellT[2][25][25][4]; //2026-12-15: 0..6 只需 1 字节; 压缩缓存占用(cellT 20KB->5KB)
//cellT[c-1][x][y][d] = typeDir(x,y,d,c)
static unsigned char cellBest[2][25][25]; //= pointType(x,y,c)(四方向取最强)
//2026-11-25: "cellBest[c]==T_FIVE 的空格"个数。evFivePointBoth/Count 原来每
//静搜节点扫 225 格只为数这个, 改成随 cellBest 增量维护后是 O(1)。
//它是 cellBest 的纯函数: 只要 cellBest 写入点全部同步, 新鲜度与原来完全一致。
static int evFiveCnt[3];
static unsigned char cellC[2][25][25]; //= classifyPoint 组合类别(EC_*)
static short cellPC[2][25][25];    //2026-12-02: = 四方向组合码(210 档), 与 cellC 同步维护

//2026-12-02: 点级四方向组合码(结构照 Rapfi 的 PCODE)。
//动机: 现有 gW 只按"四方向归约成 1 个类"计权重, 组合信息在归约时被丢掉;
//Rapfi 是每格取四方向线型组合码查表(EVALS[3876])。我们 7 类 x 4 方向去重后 210 档。
//默认关闭(EVALPC 不设), 且退化表与 gW+classFrom 逐值相同 -> 开启也不改行为, 只等拟合权重。
enum{PC_N=210};
static int gPC[PC_N];
static short pcTab[7][7][7][7];
static bool pcIdxBuilt=false,pcEnsured=false;
static void pcBuildIdx(){
	if(pcIdxBuilt)return;pcIdxBuilt=true;
	int cnt=0;
	for(int a=0;a<7;a++)for(int b=a;b<7;b++)for(int c=b;c<7;c++)for(int d=c;d<7;d++){
		pcTab[a][b][c][d]=pcTab[a][b][d][c]=pcTab[a][c][b][d]=pcTab[a][c][d][b]=(short)cnt;
		pcTab[a][d][b][c]=pcTab[a][d][c][b]=pcTab[b][a][c][d]=pcTab[b][a][d][c]=(short)cnt;
		pcTab[b][c][a][d]=pcTab[b][c][d][a]=pcTab[b][d][a][c]=pcTab[b][d][c][a]=(short)cnt;
		pcTab[c][a][b][d]=pcTab[c][a][d][b]=pcTab[c][b][a][d]=pcTab[c][b][d][a]=(short)cnt;
		pcTab[c][d][a][b]=pcTab[c][d][b][a]=pcTab[d][a][b][c]=pcTab[d][a][c][b]=(short)cnt;
		pcTab[d][b][a][c]=pcTab[d][b][c][a]=pcTab[d][c][a][b]=pcTab[d][c][b][a]=(short)cnt;
		cnt++;
	}
}
//四方向线型 -> 210 档组合码(与方向顺序无关)
static inline int pcCode(const unsigned char*t){
	int q[4]={t[0],t[1],t[2],t[3]};
	sort(q,q+4);
	return pcTab[q[0]][q[1]][q[2]][q[3]];
}
static void pcEnsure(); //前置声明: 定义在 classFrom 之后(要用它折回 9 类)
static bool pcOn(){ static bool v=(getenv("EVALPC")!=NULL); return v; }
//2026-11-04:单空点价值拆成硬威胁(FIVE..O3)/软潜力(S3/O2)两组;活三双三必须应,不参与打折
static long long evScore=0;
struct CellV{long long hi[3],lo[3],nh[3],ca[3],cb[3];};
static inline CellV cellV(int x,int y){
	CellV v;memset(&v,0,sizeof(v));
	for(int c=1;c<=2;c++){
		int k=cellC[c-1][x][y];
		long long val;
		if(pcOn()){ pcEnsure(); val=(k<EC_N)?gPC[cellPC[c-1][x][y]]:0; }
		else if(!gTableMode)val=k<EC_N?gW[k]:0;
		else val=gT[cellC[c-1][x][y]][cellC[2-c][x][y]];
		if(k<=EC_O3)v.hi[c]=val;else v.lo[c]=val;
		if(k<=EC_43)v.nh[c]=val>0?1:0;
		if(needComb()){
			int id=combIdx(cellT[c-1][x][y][0],cellT[c-1][x][y][1],cellT[c-1][x][y][2],cellT[c-1][x][y][3]);
			v.ca[c]=gComb[0][id];v.cb[c]=gComb[1][id];
		}
	}
	return v;
}
static inline void evApply(int x,int y,const CellV&o){
	CellV n=cellV(x,y);
	evScore+=(n.hi[1]+n.lo[1]-n.hi[2]-n.lo[2])-(o.hi[1]+o.lo[1]-o.hi[2]-o.lo[2]);
	evHi[1]+=n.hi[1]-o.hi[1];evLo[1]+=n.lo[1]-o.lo[1];
	evHi[2]+=n.hi[2]-o.hi[2];evLo[2]+=n.lo[2]-o.lo[2];
	evHiCnt[1]+=n.nh[1]-o.nh[1];evHiCnt[2]+=n.nh[2]-o.nh[2];
	if(needComb())for(int c=1;c<=2;c++){cmbA[c]+=n.ca[c]-o.ca[c];cmbB[c]+=n.cb[c]-o.cb[c];}
}
static bool evValid=false;        //缓存是否有效(无效时 evaluate 自动全量重建)
static bool incMode(){
	static bool v=getenv("EVALINC")==NULL||atoi(getenv("EVALINC"))!=0;
	return v;
}
//从缓存的 4 方向棋型码推出组合类别, 逻辑与 classifyPoint 完全一致
static inline int classFrom(int best,int f4,int o3){
	if(best==T_NONE)return EC_N;
	if(best<=T_O4)return best==T_FIVE?EC_FIVE:EC_O4;
	if(f4>=2)return EC_D4;
	if(f4&&o3)return EC_43;
	if(o3>=2)return EC_D3;
	if(best==T_F4)return EC_F4;
	if(best==T_O3)return EC_O3;
	if(best==T_S3)return EC_S3;
	return EC_O2;
}
//2026-12-15: calcBC 四方向循环查表化: 4 个棋型码(0..6) -> (best, class) 直查 2401 项表
static unsigned char gBCTbl[2401],gCCTbl[2401];
static bool bcTblInit=false;
static void initBCTbl(){
	if(bcTblInit)return;bcTblInit=true;
	for(int a=0;a<7;a++)for(int b=0;b<7;b++)for(int c=0;c<7;c++)for(int d=0;d<7;d++){
		int q[4]={a,b,c,d};
		int best=T_NONE,f4=0,o3=0;
		for(int i=0;i<4;i++){
			int v=q[i];
			if(v<best)best=v;
			if(v==T_O4||v==T_F4)f4++;
			if(v==T_O3)o3++;
		}
		int id=a*343+b*49+c*7+d;
		gBCTbl[id]=(unsigned char)best;
		gCCTbl[id]=(unsigned char)classFrom(best,f4,o3);
	}
}
//2026-12-02: 退化表=组合码按 classFrom 折回 9 类再取 gW, 保证"开启但未拟合"与现状逐值相同
static void pcEnsure(){
	if(pcEnsured)return;pcEnsured=true;
	pcBuildIdx();
	for(int a=0;a<7;a++)for(int b=0;b<7;b++)for(int c=0;c<7;c++)for(int d=0;d<7;d++){
		int q[4]={a,b,c,d};sort(q,q+4);
		int best=T_NONE,f4=0,o3=0;
		for(int i=0;i<4;i++){
			if(q[i]<best)best=q[i];
			if(q[i]==T_O4||q[i]==T_F4)f4++;
			if(q[i]==T_O3)o3++;
		}
		int k=classFrom(best,f4,o3);
		gPC[pcTab[a][b][c][d]]=(k<EC_N)?gW[k]:0;
	}
	//EVALPCW=文件: 每行 "码 分值", 覆盖对应档(拟合结果从这里灌进来)
	const char*f=getenv("EVALPCW");
	if(!f)return;
	FILE*fp=fopen(f,"r");
	if(!fp){fprintf(stderr,"[pcw] cannot open %s\n",f);return;}
	int code,val,n=0;
	while(fscanf(fp,"%d %d",&code,&val)==2){
		if(code>=0&&code<PC_N){gPC[code]=val;n++;}
	}
	fclose(fp);
	fprintf(stderr,"[pcw] loaded %d entries from %s\n",n,f);
}

//2026-11-25: 一次扫 4 方向同时得到 best/f4/o3 并写回 cellBest/cellC。
//原实现分两个函数各扫一遍(共 8 次方向检查, 两函数已于 11-25 清理),
//合并成 2 次。evOnPut/evOnUndo 的 40 格循环里每个"棋型真的变了"的格子都走
//这条路径, 是 profile 里最大的 self time 来源。判定式与原来逐字相同。
static inline void calcBC(int c,int x,int y){
	const unsigned char*t=cellT[c-1][x][y];
	int id=t[0]*343+t[1]*49+t[2]*7+t[3];
	int best=gBCTbl[id];
	unsigned char&cb=cellBest[c-1][x][y];
	if(cb==T_FIVE)evFiveCnt[c]--; //成五点计数跟着 cellBest 一起动
	cb=best;
	if(best==T_FIVE)evFiveCnt[c]++;
	cellC[c-1][x][y]=gCCTbl[id];
	if(pcOn())cellPC[c-1][x][y]=(short)pcCode(cellT[c-1][x][y]); //2026-12-15: EVALPC 默认关时 pcCode(4元素sort)纯白算
}
//重算一个空格的缓存(4方向全算)并修正运行总和
static inline void evRefreshCell(int x,int y){
	CellV old=cellV(x,y);
	for(int c=1;c<=2;c++){
		for(int d=0;d<4;d++)cellT[c-1][x][y][d]=typeDirCached(x,y,d,c); //查码表 O(1), 不再重新编码 11 格
		calcBC(c,x,y); //best+class 一遍算出(原来分两次扫同样的 4 方向)
	}
	evApply(x,y,old);
}
//2026-12-15: 默认配置(pc/gT/comb 全关)下的增量评分快版: 直接按类别差加减 evHi/evLo/evHiCnt/evScore,
//不构造 CellV(120B memset+拷贝). 语义与 cellV/evApply 的默认分支逐项相同.
static inline void evScoreDelta(int c,int k,int sign){
	long long val=(k<EC_N)?gW[k]:0;
	if(k<=EC_O3)evHi[c]+=sign*val;else evLo[c]+=sign*val;
	if(k<=EC_43)evHiCnt[c]+=sign*(val>0?1:0);
	if(c==1)evScore+=sign*val;else evScore-=sign*val;
}
static inline bool evFastMode(){return !gTableMode&&!pcOn()&&!needComb();}
//只重算一个空格在方向 d 上的缓存(其余 3 方向未受本次落子影响)
static inline void evRefreshDir(int x,int y,int d){
	//快速跳过: 该方向棋型没变时, 单方向类别与总分会完全相同, 无需重算。
	//落一子对"距离 3~5 的格子"多数情况下棋型不变(本来就是 T_NONE 或低阶), 实测能省掉大部分开销。
	int tb=typeDirCached(x,y,d,1),tw=typeDirCached(x,y,d,2);
	int ch0=cellT[0][x][y][d]!=tb,ch1=cellT[1][x][y][d]!=tw;
	if(!ch0&&!ch1)return;
	if(evFastMode()){ //2026-12-15: 只动真正变色的那一侧
		if(ch0){int o=cellC[0][x][y];cellT[0][x][y][d]=tb;calcBC(1,x,y);evScoreDelta(1,o,-1);evScoreDelta(1,cellC[0][x][y],+1);}
		if(ch1){int o=cellC[1][x][y];cellT[1][x][y][d]=tw;calcBC(2,x,y);evScoreDelta(2,o,-1);evScoreDelta(2,cellC[1][x][y],+1);}
		return;
	}
	CellV old=cellV(x,y);
	cellT[0][x][y][d]=tb;cellT[1][x][y][d]=tw;
	calcBC(1,x,y);calcBC(2,x,y); //best+class 各一遍(原来 4 次 4 方向扫描)
	evApply(x,y,old);
}
//2026-12-15: 落/撤子邻格偏移表(原 4方向x8偏移二重循环, 每节点跑 ~64 次), 预计算去掉乘法与内层分支
static signed char evOffX[32],evOffY[32],evOffW[32],evOffD[32];
static int evOffN=0;
static void initEvOff(){
	if(evOffN)return;
	for(int d=0;d<4;d++)for(int s=-4;s<=4;s++){
		if(!s)continue;
		evOffX[evOffN]=dx[d]*s;evOffY[evOffN]=dy[d]*s;evOffW[evOffN]=(s>0)?(5-s):(4-s);evOffD[evOffN]=d;evOffN++; //2026-12-16: 紧凑码 gPatTbl[59049] 的位权索引
	}
}
//2026-12-16 nbtab: 每格预先算好的界内邻格表(nx,ny,方向,权重), w=0 作结束标记。
//把 evOnPut/evOnUndo 里 32 次循环的 4 次越界比较 + 坐标加法 + gP3Tbl 查表, 换成紧凑表遍历。
struct EvNbEnt{unsigned char x,y,d;unsigned short w;};
static EvNbEnt evNb[25][25][33];
static bool evNbInit=false;
static void initEvNb(){
	if(evNbInit)return;
	evNbInit=true;
	int p3[11];p3[0]=1;for(int i=1;i<11;i++)p3[i]=p3[i-1]*3; //首次 evRebuild 调用时 gP3Tbl 可能还没填
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		EvNbEnt*p=evNb[x][y];
		for(int i=0;i<evOffN;i++){
			int nx=x+evOffX[i],ny=y+evOffY[i];
			if(nx<1||nx>N||ny<1||ny>N)continue;
			p->x=(unsigned char)nx;p->y=(unsigned char)ny;p->d=(unsigned char)evOffD[i];p->w=(unsigned short)p3[evOffW[i]];
			p++;
		}
		p->x=0;p->y=0;p->d=0;p->w=0;
	}
}
struct EvUndoEnt{unsigned char col,x,y,d,oldT,oldBest,oldC;};
struct EvSnapFrame{
	long long score,hi[3],lo[3],hiCnt[3],fiveCnt[3],link[3],ctr[3];
	unsigned char t0[4],t1[4],b0,b1,c0,c1;
	int undoTop;
};
static EvUndoEnt evEnts[65536];
static EvSnapFrame evSnaps[512];
static int evEntTop=0,evSnapTop=0;
//全量重建缓存: searchBest 开头调用一次(每步一次, ~1800 次 typeDir, 可忽略)
void evRebuild(){
	initSC();
	initBCTbl();
	initEvOff();
	initEvNb(); //2026-12-16 nbtab
	if(!tInit)initTable();
	evScore=0;
	initComb();
	cmbA[1]=cmbA[2]=cmbB[1]=cmbB[2]=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)for(int c=0;c<2;c++)for(int d=0;d<4;d++)cellT[c][x][y][d]=T_NONE;
	evHi[1]=evLo[1]=evHi[2]=evLo[2]=0;
	evHiCnt[1]=evHiCnt[2]=0;
	//成五点计数起点: cellBest 必须先全部归 T_NONE, 否则 calcBC 会按旧值误减
	for(int x=0;x<2;x++)for(int y=0;y<25;y++)for(int z=0;z<25;z++)cellBest[x][y][z]=T_NONE;
	evFiveCnt[1]=evFiveCnt[2]=0;
	rebuildShape();
	patRebuildAll(); //全盘模式码重建(每步一次): 之后落子只要对 40 个邻格做加法
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y]){
			cellC[0][x][y]=EC_N;cellC[1][x][y]=EC_N;
			cellBest[0][x][y]=T_NONE;cellBest[1][x][y]=T_NONE;
			continue;
		}
		cellC[0][x][y]=EC_N;cellC[1][x][y]=EC_N; //先清零:evRefreshCell 修正总和时旧类别必须是"净贡献0"
		evRefreshCell(x,y);
	}
	segRebuild();
	evEntTop=0;evSnapTop=0; //快照栈在每步重建时应为空(安全复位)
	evValid=true;
}
bool evReady(){return evValid;}
void evInvalidate(){evValid=false;segValid=false;}
//落子后调用(bd[x][y] 已写入)。被占格退出统计, 周围 4 线 8 邻居x4 格重算。
//vcf/vct/wbook 直接改 bd 但不调这里: 它们都在 searchBest 的 evRebuild 之后
//且"放-收"严格配对、不读缓存, 所以缓存仍然有效。
//2026-12-16: 落子快照撤销。evOnPut 在快速路径下把被改动的邻格旧缓存与全部总和压栈,
//evOnUndo 弹栈直接还原(只需 gCode 反向加减), 省掉撤销时 ~32x2 次模式查表和 calcBC。
static inline void evPushEnt(int col,int x,int y,int d){
	EvUndoEnt &e=evEnts[evEntTop++];
	e.col=(unsigned char)col;e.x=(unsigned char)x;e.y=(unsigned char)y;e.d=(unsigned char)d;
	e.oldT=cellT[col][x][y][d];e.oldBest=cellBest[col][x][y];e.oldC=cellC[col][x][y];
}
//快速路径专用(evFastMode 为真): 与 evRefreshDir 的快速分支逐项相同, 仅改动前记旧值
static inline void evRefreshDirSnap(int x,int y,int d){
	int tb=typeDirCached(x,y,d,1),tw=typeDirCached(x,y,d,2);
	int ch0=cellT[0][x][y][d]!=tb,ch1=cellT[1][x][y][d]!=tw;
	if(!ch0&&!ch1)return;
	if(ch0){
		evPushEnt(0,x,y,d);
		int o=cellC[0][x][y];
		cellT[0][x][y][d]=tb;calcBC(1,x,y);
		int nc=cellC[0][x][y];
		if(nc!=o){evScoreDelta(1,o,-1);evScoreDelta(1,nc,+1);}
	}
	if(ch1){
		evPushEnt(1,x,y,d);
		int o=cellC[1][x][y];
		cellT[1][x][y][d]=tw;calcBC(2,x,y);
		int nc=cellC[1][x][y];
		if(nc!=o){evScoreDelta(2,o,-1);evScoreDelta(2,nc,+1);}
	}
}
void evOnPut(int x,int y){
	if(!evValid)return; //容错: 缓存无效时反正会走 evRebuild 全量兜底
	bool snap=evFastMode();
	EvSnapFrame *fp=0;
	if(snap){
		fp=&evSnaps[evSnapTop++];
		fp->score=evScore;
		for(int i=1;i<=2;i++){
			fp->hi[i]=evHi[i];fp->lo[i]=evLo[i];fp->hiCnt[i]=evHiCnt[i];
			fp->fiveCnt[i]=evFiveCnt[i];fp->link[i]=evLink[i];fp->ctr[i]=evCtr[i];
		}
		memcpy(fp->t0,cellT[0][x][y],4);memcpy(fp->t1,cellT[1][x][y],4);
		fp->b0=cellBest[0][x][y];fp->b1=cellBest[1][x][y];
		fp->c0=cellC[0][x][y];fp->c1=cellC[1][x][y];
		fp->undoTop=evEntTop;
	}
	segTouch(x,y);
	int c=bd[x][y];
	CellV o;
	if(snap){
		int k0=cellC[0][x][y],k1=cellC[1][x][y];
		long long v0=(k0<EC_N)?gW[k0]:0,v1=(k1<EC_N)?gW[k1]:0;
		long long h0=(k0<=EC_O3)?v0:0,l0=(k0<=EC_O3)?0:v0;
		long long h1=(k1<=EC_O3)?v1:0,l1=(k1<=EC_O3)?0:v1;
		evScore-=(h0+l0)-(h1+l1);
		evHi[1]-=h0;evLo[1]-=l0;evHi[2]-=h1;evLo[2]-=l1;
		evHiCnt[1]-=(k0<=EC_43&&v0>0?1:0);evHiCnt[2]-=(k1<=EC_43&&v1>0?1:0);
	}else{
		o=cellV(x,y);
		evScore-=(o.hi[1]+o.lo[1])-(o.hi[2]+o.lo[2]);
		evHi[1]-=o.hi[1];evLo[1]-=o.lo[1];evHi[2]-=o.hi[2];evLo[2]-=o.lo[2];
		evHiCnt[1]-=o.nh[1];evHiCnt[2]-=o.nh[2];
	}
	if(!snap&&needComb())for(int c=1;c<=2;c++){cmbA[c]-=o.ca[c];cmbB[c]-=o.cb[c];} //被占格子退出统计
	cellC[0][x][y]=EC_N;cellC[1][x][y]=EC_N;cellPC[0][x][y]=0;cellPC[1][x][y]=0;
	if(cellBest[0][x][y]==T_FIVE)evFiveCnt[1]--; //被占格退出成五点统计(与 evOnUndo 镜像)
	if(cellBest[1][x][y]==T_FIVE)evFiveCnt[2]--;
	cellBest[0][x][y]=T_NONE;cellBest[1][x][y]=T_NONE;
	for(int d=0;d<4;d++){cellT[0][x][y][d]=T_NONE;cellT[1][x][y][d]=T_NONE;}
	if(c<1||c>2)return;
	evLink[c]+=linkAt(x,y,c);evCtr[c]+=ctrAt(x,y);
	//2026-12-15: 合并 patShift 与刷新循环(同一趟 32 格, 省一次遍历/边界判定; 每格先增码再刷新, 与原顺序等价)
	//2026-12-15: 邻格偏移表化(保持 d 分组顺序)
	if(snap){
		for(const EvNbEnt*p=evNb[x][y];p->w;p++){
			int nx=p->x,ny=p->y;
			if(bd[nx][ny])continue;
			int w=p->w;
			int d=p->d;
			gCode[c-1][nx][ny][d]+=w;
			gCode[2-c][nx][ny][d]+=2*w;
			evRefreshDirSnap(nx,ny,d);
		}
	}else{
		for(const EvNbEnt*p=evNb[x][y];p->w;p++){
			int nx=p->x,ny=p->y;
			if(bd[nx][ny])continue;
			int w=p->w;
			int d=p->d;
			gCode[c-1][nx][ny][d]+=w;
			gCode[2-c][nx][ny][d]+=2*w;
			evRefreshDir(nx,ny,d);
		}
	}
	if(nnueOn())nnueUpdate(x,y,bd[x][y],1); //NNUE 累加器与棋盘同步(落子后 x,y 已写入)
}
//撤子后调用(bd[x][y] 已清零)。与 evOnPut 镜像: 该格重新入统计, 邻居重算。
void evOnUndo(int x,int y,int c){
	if(!evValid)return;
	if(evFastMode()){ //2026-12-16: 快照还原(与 evOnPut 的 snap 帧严格 LIFO 对应)
		EvSnapFrame &f=evSnaps[--evSnapTop];
		for(const EvNbEnt*p=evNb[x][y];p->w;p++){
			int nx=p->x,ny=p->y;
			if(bd[nx][ny])continue;
			int w=p->w;
			int d=p->d;
			gCode[c-1][nx][ny][d]-=w;
			gCode[2-c][nx][ny][d]-=2*w;
		}
		while(evEntTop>f.undoTop){
			EvUndoEnt &e=evEnts[--evEntTop];
			cellT[e.col][e.x][e.y][e.d]=e.oldT;
			cellBest[e.col][e.x][e.y]=e.oldBest;
			cellC[e.col][e.x][e.y]=e.oldC;
		}
		memcpy(cellT[0][x][y],f.t0,4);memcpy(cellT[1][x][y],f.t1,4);
		cellBest[0][x][y]=f.b0;cellBest[1][x][y]=f.b1;
		cellC[0][x][y]=f.c0;cellC[1][x][y]=f.c1;
		evScore=f.score;
		for(int i=1;i<=2;i++){
			evHi[i]=f.hi[i];evLo[i]=f.lo[i];evHiCnt[i]=f.hiCnt[i];
			evFiveCnt[i]=f.fiveCnt[i];evLink[i]=f.link[i];evCtr[i]=f.ctr[i];
		}
		if(nnueOn())nnueUpdate(x,y,c,0);
		return;
	}
	segTouch(x,y);
	evLink[c]-=linkAt(x,y,c);evCtr[c]-=ctrAt(x,y);
	//2026-12-15: 合并 patShift(-1) 与刷新循环(等价于原两步)
	for(const EvNbEnt*p=evNb[x][y];p->w;p++){
		int nx=p->x,ny=p->y;
		if(bd[nx][ny])continue;
		int w=p->w;
		int d=p->d;
		gCode[c-1][nx][ny][d]-=w;
		gCode[2-c][nx][ny][d]-=2*w;
		evRefreshDir(nx,ny,d);
	}
	//2026-12-15 试验: 该格码在占期间从未被改(patShift 跳过 s=0 与所有被占格), 腾空后即为原值, 不重建
	evRefreshCell(x,y); //该格重新变空(old 类别是 EC_N, 净贡献 0)
	if(nnueOn())nnueUpdate(x,y,c,0);
}
//2026-12-02: VCT 专用【轻量】增量更新。VCT 只读 cellBest / cellT / evFiveCnt / 码表(gPatTbl),
//不读评估总分与棋型类别, 所以整趟维护可以省掉 evScore / evHi / evLo / evHiCnt / cmbA / cmbB /
//evLink / evCtr / segment / cellC / cellPC。
//正确性前提: 必须严格 put/undo 成对。期间这些字段保持"未落子"的原值(既没被写脏也没被漏写),
//所以 VCT 返回后评估缓存与真实棋盘仍然逐字一致 —— 等价于这些子从没落过。
static inline void calcBest(int c,int x,int y){
	const unsigned char*t=cellT[c-1][x][y];
	int best=T_NONE;
	for(int d=0;d<4;d++){int v=t[d];if(v<best)best=v;}
	unsigned char&cb=cellBest[c-1][x][y];
	if(cb==T_FIVE)evFiveCnt[c]--;
	cb=best;
	if(best==T_FIVE)evFiveCnt[c]++;
}
static inline void evRefreshDirLite(int x,int y,int d){
	int tb=typeDirCached(x,y,d,1),tw=typeDirCached(x,y,d,2);
	if(cellT[0][x][y][d]==tb&&cellT[1][x][y][d]==tw)return;
	cellT[0][x][y][d]=tb;cellT[1][x][y][d]=tw;
	calcBest(1,x,y);calcBest(2,x,y);
}
static inline void evRefreshCellLite(int x,int y){
	for(int c=1;c<=2;c++){
		for(int d=0;d<4;d++)cellT[c-1][x][y][d]=typeDirCached(x,y,d,c);
		calcBest(c,x,y);
	}
}
void evOnPutLite(int x,int y){
	if(!evValid)return;
	int c=bd[x][y];
	if(cellBest[0][x][y]==T_FIVE)evFiveCnt[1]--;
	if(cellBest[1][x][y]==T_FIVE)evFiveCnt[2]--;
	cellBest[0][x][y]=T_NONE;cellBest[1][x][y]=T_NONE;
	for(int d=0;d<4;d++){cellT[0][x][y][d]=T_NONE;cellT[1][x][y][d]=T_NONE;}
	if(c<1||c>2)return;
	patShift(x,y,c,+1);
	for(const EvNbEnt*p=evNb[x][y];p->w;p++){
		int nx=p->x,ny=p->y;
		if(bd[nx][ny])continue;
		evRefreshDirLite(nx,ny,p->d);
	}
	if(nnueOn())nnueUpdate(x,y,bd[x][y],1);
}
void evOnUndoLite(int x,int y,int c){
	if(!evValid)return;
	patShift(x,y,c,-1);
	for(const EvNbEnt*p=evNb[x][y];p->w;p++){
		int nx=p->x,ny=p->y;
		if(bd[nx][ny])continue;
		evRefreshDirLite(nx,ny,p->d);
	}
	evRefreshCellLite(x,y);
	if(nnueOn())nnueUpdate(x,y,c,0);
}
//自检: 缓存与"全盘重算"逐格比对 + 总和比对。EVCHK=1 时 searchBest 末尾调用。
bool evSelfCheck(){
	if(!evValid)return true;
	if(!segSelfCheck()){fprintf(stderr,"[EVCHK] seg cache mismatch\n");return false;}
	long long sum=0;bool ok=true;int bad=0;
	long long a1=0,a2=0,b1=0,b2=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		for(int c=1;c<=2;c++){
			int id=combIdx(cellT[c-1][x][y][0],cellT[c-1][x][y][1],cellT[c-1][x][y][2],cellT[c-1][x][y][3]);
			long long va=gComb[0][id],vb=gComb[1][id];
			if(c==1){a1+=va;b1+=vb;}else{a2+=va;b2+=vb;}
		}
	}
	if(a1!=cmbA[1]||a2!=cmbA[2]||b1!=cmbB[1]||b2!=cmbB[2]){
		fprintf(stderr,"[EVCHK] comb cache mismatch\n");ok=false;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int cb=classifyPoint(x,y,1),cw=classifyPoint(x,y,2);
		if(cb!=cellC[0][x][y]||cw!=cellC[1][x][y]){
			if(bad<5)fprintf(stderr,"[EVCHK] (%d,%d) cache B/W=%d/%d full=%d/%d\n",
				x,y,cellC[0][x][y],cellC[1][x][y],cb,cw);
			bad++;ok=false;
		}
		long long net=(!gTableMode)
			? (long long)(cb<EC_N?gW[cb]:0)-(cw<EC_N?gW[cw]:0)
			: (long long)gT[cb][cw]-gT[cw][cb];
		sum+=net;
	}
	if(sum!=evScore){
		fprintf(stderr,"[EVCHK] sum mismatch: inc=%lld full=%lld\n",evScore,sum);
		ok=false;
	}
	for(int c=1;c<=2;c++){ //成五点计数自检
		int cnt=0;
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
			if(!bd[x][y]&&cellBest[c-1][x][y]==T_FIVE)cnt++;
		if(cnt!=evFiveCnt[c]){
			fprintf(stderr,"[EVCHK] five cnt mismatch c=%d inc=%d full=%d\n",c,evFiveCnt[c],cnt);
			ok=false;
		}
	}
	return ok;
}
//2026-12-16: 快速路径缓存全量自检(EVFASTCHK=1): 保存当前缓存 -> evRebuild 从棋盘重算 -> 逐字节比对
bool evFastCheck(){
	if(!evValid)return true;
	static unsigned char st[2][25][25][4],sb[2][25][25],sc[2][25][25];
	memcpy(st,cellT,sizeof cellT);memcpy(sb,cellBest,sizeof cellBest);memcpy(sc,cellC,sizeof cellC);
	long long ss=evScore;
	long long sh[3],sl[3],sn[3],sf[3],sk[3],sr[3];
	for(int i=0;i<3;i++){sh[i]=evHi[i];sl[i]=evLo[i];sn[i]=evHiCnt[i];sf[i]=evFiveCnt[i];sk[i]=evLink[i];sr[i]=evCtr[i];}
	evRebuild();
	bool ok=true;
	if(memcmp(st,cellT,sizeof cellT)!=0){fprintf(stderr,"[EVFASTCHK] cellT mismatch\n");ok=false;}
	if(memcmp(sb,cellBest,sizeof cellBest)!=0){fprintf(stderr,"[EVFASTCHK] cellBest mismatch\n");ok=false;}
	if(memcmp(sc,cellC,sizeof cellC)!=0){fprintf(stderr,"[EVFASTCHK] cellC mismatch\n");ok=false;}
	if(ss!=evScore){fprintf(stderr,"[EVFASTCHK] score %lld vs %lld\n",ss,evScore);ok=false;}
	for(int i=0;i<3;i++){
		if(sh[i]!=evHi[i]||sl[i]!=evLo[i]||sn[i]!=evHiCnt[i]||sf[i]!=evFiveCnt[i]||sk[i]!=evLink[i]||sr[i]!=evCtr[i]){
			fprintf(stderr,"[EVFASTCHK] sums mismatch idx=%d\n",i);ok=false;
		}
	}
	return ok;
}
//---- 读缓存的快速版威胁扫描(供 search 使用; vcf/vct 仍用 threat.cpp 原版) ----
//语义与 vcf.cpp 的 winPoint 相同(返回扫描序第一个成五点), 但 O(1) 查表
int winPointCache(int c){
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
		if(!bd[x][y]&&cellBest[c-1][x][y]==T_FIVE)return x*100+y;
	return 0;
}
//2026-12-02: VCT 用的"立即胜"判定(成五/活四/双冲四)。
//判定集合与 vct.cpp 原 attImmediateWin 逐项相同(五点 O(1) -> 活四 -> 双冲四),
//但不再分配临时 vector、不再 sort, 也不再额外扫一遍赢点: 把"成五"并进同一趟扫描。
//威胁点必然贴近已有子(成四要在 5 格内凑 3 子), 扫包围框+4 与全盘等价。
int evImmediateWin(int c){
	if(evFiveCnt[c]>0)return winPointCache(c);
	//全盘 1..N: VCT 内部直接改 bd 不刷新包围框, 用 scanRange 会漏掉框外的威胁点
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int t=cellBest[c-1][x][y];
		if(t<=T_O4)return x*100+y;
		if(t==T_F4&&doubleType(x,y,c)==2)return x*100+y;
	}
	return 0;
}
//2026-11-25: 一次遍历同时判断双方是否有成五点。静搜每节点原本要独立扫两遍全盘
//(判己方 + 判对方), 合并成一遍; 两边都找到就提前退出。
//返回 bit0=my 有成五点, bit1=opp 有成五点。
int evFivePointBoth(int my,int opp){
	int r=0;
	if(evFiveCnt[my]>0)r|=1;   //O(1): 计数在 calcBC 里增量维护
	if(evFiveCnt[opp]>0)r|=2;
	return r;
}
//2026-12-16 simdscan: 不变量——已占格的 cellBest 恒为 T_NONE(6), 所以判 "<=minT(<=T_O2)"
//不再需要读 bd。用 SSE2 一次比较一行 15 个字节, 只对命中位 push, 顺序与原全盘扫描一致(x,y 升序)。
static inline void scanThrSIMD(int c,int minT,vector<pair<int,int> >&v){
	__m128i lim=_mm_set1_epi8((char)(minT+1)); // lim > d  <=> d <= minT (d 取值 0..6, 有符号比较安全)
	for(int x=1;x<=N;x++){
		const unsigned char* row=&cellBest[c-1][x][0]; // row[1..N] 是本行候选
		__m128i d=_mm_loadu_si128((const __m128i*)(row+1)); // 读 row[1..16], 行宽 25 合法
		int mask=_mm_movemask_epi8(_mm_cmpgt_epi8(lim,d))&0x7FFF; // 只要 y=1..15
		while(mask){
			int bit=__builtin_ctz(mask);mask&=mask-1;
			int y=bit+1;
			v.push_back(make_pair((int)row[y],x*100+y));
		}
	}
}
//语义与 threat.cpp 的 genThreats 完全相同(威胁点必然在棋子4格内, 全盘扫描等价)
void genThreatsCache(int c,int minType,vector<pair<int,int> >&v){
	v.clear();
	if(minType<=T_O2){scanThrSIMD(c,minType,v);sort(v.begin(),v.end());return;}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int t=cellBest[c-1][x][y];
		if(t<=minType)v.push_back(make_pair(t,x*100+y));
	}
	sort(v.begin(),v.end());
}
//2026-11-25: 一次遍历同时收集"己方 >=minT1"和"对方 >=minT2"的威胁点。
//2026-12-16 simdscan: 静搜/主搜索热路径改走 SSE2 行比较, 不再逐格读 bd 与两次查表分支。
//2026-12-16 pairsort: 本函数两个调用方(addThreatMoves/genQ)随后都会对合并结果整体 sort,
// 且去重只依赖集合不依赖顺序(己方表先入, 同点保留己方表项), 所以这里不再对 v1/v2 各自排序。
// genThreatsCache 仍保留排序(其调用方 vct.cpp 依赖"已按威胁等级降序")。
void genThreatsPairCache(int pl,int minT1,int minT2,
		std::vector<std::pair<int,int> >&v1,std::vector<std::pair<int,int> >&v2){
	v1.clear();v2.clear();
	if(minT1<=T_O2&&minT2<=T_O2){
		scanThrSIMD(pl,minT1,v1);
		scanThrSIMD(3-pl,minT2,v2);
		return;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int m=x*100+y;
		int b1=cellBest[pl-1][x][y];
		int b2=cellBest[2-pl][x][y];
		if(b1<=minT1)v1.push_back(make_pair(b1,m));
		if(b2<=minT2)v2.push_back(make_pair(b2,m));
	}
}
//c 有多少个成五点(替换已删除的 twoFive 全盘扫描)
int evFivePointCount(int c){
	return evFiveCnt[c]; //O(1), 语义同原全盘扫描(只数空格)
}
//c 是否存在 <=minType 的威胁点(替换已删除的 hasFour 全盘扫描)
bool evHasThreat(int c,int minType){
	if(minType<=T_O2){
		__m128i lim=_mm_set1_epi8((char)(minType+1));
		for(int x=1;x<=N;x++){
			const unsigned char* row=&cellBest[c-1][x][0];
			__m128i d=_mm_loadu_si128((const __m128i*)(row+1));
			if(_mm_movemask_epi8(_mm_cmpgt_epi8(lim,d))&0x7FFF)return true;
		}
		return false;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
		if(!bd[x][y]&&cellBest[c-1][x][y]<=minType)return true;
	return false;
}

int pointVal(int x,int y,int c){
	initSC();
	if(evValid&&!bd[x][y]){ //缓存路径: O(1) 查表
		int k=cellC[c-1][x][y];
		return k<EC_N?gW[k]:0;
	}
	int k=classifyPoint(x,y,c);
	return k<EC_N?gW[k]:0;
}

//2026-11-25: 该空点是否我方"双威胁"(双三/四三/双四)。O(1) 查增量缓存。
//走子生成原先用 pointVal>=SC_D3 判断, 但 SC_D3 与 gW 量纲不匹配恒假, 分支从未生效;
//改为直接判类别, 与权重数值无关。
bool evIsDoubleThreat(int x,int y,int c){
	initSC();
	int k;
	if(evValid&&!bd[x][y])k=cellC[c-1][x][y];
	else k=classifyPoint(x,y,c);
	return k==EC_D3||k==EC_43||k==EC_D4;
}
static bool hasNear(int x,int y){ //该空点附近有子吗
	for(int d=0;d<4;d++)for(int s=-1;s<=1;s+=2){
		int nx=x+dx[d]*s,ny=y+dy[d]*s;
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny])return 1;
	}
	return 0;
}
int evalSide(int c){
	initSC();
	if(!tInit)initTable();
	long long s=0;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	if(!gTableMode){
		//快速路径: 退化表(gT[i][j]=gW[i])时只算我方棋型, 与重构前完全一致
		for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
			if(bd[x][y]||!hasNear(x,y))continue;
			int k=classifyPoint(x,y,c);
			if(k<EC_N)s+=gW[k];
		}
		return (int)s;
	}
	//二维表路径: 每格要查双方类别(约慢一倍), 只在标定高级权重时使用
	int o=3-c;
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!hasNear(x,y))continue;
		s+=gT[classifyPoint(x,y,c)][classifyPoint(x,y,o)];
	}
	return (int)s;
}
//2026-11-25: 本函数只被工具/标定使用(diag_*, test_eval)。搜索走 evalStm(增量路径),
//不看 EVALINC —— 所以"EVALINC=0 回退旧全量路径"只对本函数成立, 对棋力零影响。
int evaluate(int ply){
	initSC();
	if(!tInit)initTable();
	(void)ply;
	int s;
	if(incMode()){
		//增量路径: O(1) 读运行总和。缓存无效(开局/工具直接调用)时自动重建。
		//注意: 与旧路径唯一的语义差别是这里统计全盘空格(旧路径只扫 bbox+2),
		//bbox 外 3~4 格处的棋型也被计入, 语义上更完整且与 bbox 无关(TT 更稳)。
		if(!evValid)evRebuild();
		s=(int)evScore;
	}else{
		int b=evalSide(1),w=evalSide(2);
		s=b-w; //严格对称:同一函数算黑白,值差=局势
	}
	if(s>400000)s=400000;
	else if(s<-400000)s=-400000;
	return s; //黑方视角
}

//(x,y) 是否为 c 的成五点(增量缓存 O(1) 查询, staged movegen 用)
int pointTypeCache(int x,int y,int c){
	//缓存无效时退回原始计算(测试/工具可能在 evRebuild 之前调用)
	if(!evValid)return pointType(x,y,c); //缓存未建时退回原始计算
	return cellBest[c-1][x][y];
}
bool evFivePointAt(int c,int x,int y){
	return !bd[x][y]&&cellBest[c-1][x][y]==T_FIVE;
}

//2026-11-04:当前行棋方视角评估(negamax),默认参数下与 evaluate()+视角翻转严格等价
//攻:my全部潜力*ATK;守:opp硬威胁满分、opp软潜力*DEF;硬防守永不打折=>进攻模式不会漏必应手
//tempo:我方高阶逼迫点数(抢先手/保持压迫),早期权重更高,对应#7的side-to-move结论
//link/center:连接度与中心空间,治"落子稀松/下在无子力一侧"
//2026-12-10: 手工评估本体(原 evalStm 全部内容)，抽出以便与 NNUE 按比例混合
static int evalHand(int stm,int ply){
	initSC();initCfg();
	if(!tInit)initTable();
	if(!evValid)evRebuild();
	if(fullMode()){
		initComb();
		int o=3-stm;
		long long s=(cmbA[stm]+segScore[stm])-(cmbB[o]+segScore[o]);
		if(s>400000)s=400000;else if(s<-400000)s=-400000;
		return (int)s;
	}
	if(segMode()){
		static int gSegScale=[](){const char*e=getenv("SEGSCALE");int v=e?atoi(e):1;return v<1?1:v;}();
		long long s=(segScore[stm]-segScore[3-stm])*gSegScale;
		long long cap=400000LL*gSegScale;
		if(s>cap)s=cap;else if(s<-cap)s=-cap;
		return (int)s;
	}
	int o=3-stm;
	long long s=(evHi[stm]+evLo[stm])*gAtk/1000
		-(evHi[o]*1000+evLo[o]*gDef)/1000;
	if(gTempo){
		long long t=(long long)gTempo*(evHiCnt[stm]*2-evHiCnt[o]);
		if(ply<20)t=t*(120-ply*3)/100;
		s+=t;
	}
	if(gLink)s+=(long long)gLink*(evLink[stm]-evLink[o]);
	if(gCenter)s+=(long long)gCenter*(evCtr[stm]-evCtr[o]);
	if(s>400000)s=400000;
	else if(s<-400000)s=-400000;
	return (int)s;
}

int evalStm(int stm,int ply){
	static int gBlend=[](){const char*e=getenv("NNUEBLEND");int v=e?atoi(e):100;if(v<0)v=0;if(v>100)v=100;return v;}(); //NNUE 占比% (默认100=纯NNUE, 0=纯手工)
	bool nn=(nnueOn()&&nnueReady());
	if(nn&&gBlend>=100)return nnueEvalAcc(stm);
	int h=evalHand(stm,ply);
	if(nn&&gBlend>0)return (int)(((long long)h*(100-gBlend)+(long long)nnueEvalAcc(stm)*gBlend)/100);
	return h;
}

// ---------- src_all/threat.cpp ----------
#include<bits/stdc++.h>
using namespace std;
RunInfo runAt(int x,int y,int d,int c){
	RunInfo r;r.len=1;r.op=0;
	for(int s=-1;s<=1;s+=2){
		int cnt=0,nx=x+dx[d]*s,ny=y+dy[d]*s;
		while(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny]==c){
			cnt++;nx+=dx[d]*s;ny+=dy[d]*s;
		}
		r.len+=cnt;
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&!bd[nx][ny])r.op|=(s<0?1:2);
	}
	return r;
}
int typeDirOld(int x,int y,int d,int c){
	RunInfo r=runAt(x,y,d,c);
	if(r.len>=5)return T_FIVE;
	if(r.len==4)return r.op==3?T_O4:(r.op?T_F4:T_NONE);
	if(r.len==3)return r.op==3?T_O3:(r.op?T_S3:T_NONE);
	if(r.len==2)return r.op==3?T_O2:T_NONE;
	return T_NONE;
}
// ============ 9+2 格窗口棋型表 (2026-10-30, 思路抄自 Rapfi 的 shape 表) ============
// 旧 typeDir 只数"连续棋子", 完全看不见跳棋型——X.XXX(跳四)/XX.X(跳三)/
// X.X.X(双跳)一律按"无棋型"处理, 这是评估信息量天花板的头号来源。新方案:
//   以 (x,y) 为中心取方向 d 上 11 格窗口(±5), 编码成 3^11=177147 个模式码,
//   启动时用"暴力但精确"的递归分类器逐码填表: 模式码 -> 棋型。运行时 O(11) 编码+查表。
//   窗口取 ±5 而不是 ±4 的原因: 跳活三补一子成"活四"后, 活四的两个成五点
//   可以在距离中心 5 的位置(例: _XXXX_ 中间是跳三时), ±4 会把活三错判成眠三。
// 参考分类器定义(对颜色 c, 中心 Q 为空点, 假设 Q 落 c 后):
//   1. 窗口内任一含 Q 的 5 连段全为 c                          -> T_FIVE
//   2. "补一子即成五"的空点(成五点)有 >=2 个(互不相同)          -> T_O4 (对手堵不完, 等价活四)
//      成五点恰 1 个                                          -> T_F4 (冲四, 含跳四)
//   3. 再补一子后出现 T_O4 级结构                               -> T_O3 (活三, 含跳活三)
//      再补一子后出现冲四                                      -> T_S3 (眠三, 含跳眠三)
//   4. 再补两子后出现活四/成五                                 -> T_O2 (活二, 含跳活二)
//   5. 否则                                                    -> T_NONE
// 正确性要点: 含中心的 5 连段全部落在 ±5 窗口内(共 5+2*? 段, 边界用"墙"=对方处理);
// "成五点"所在 5 连段内不允许有墙, 且其余 4 格必须是真棋子。
unsigned char gPatTbl[59049]; //3^10 紧凑码(2026-12-16: 中心格恒空不编码, 原 3^11 有效值只占 1/3 且稀疏分布在 173KB 里)
static bool patInit=false;
static int patCode(int x,int y,int d,int c){
	int idx=0,p3=1;
	for(int k=-5;k<=5;k++){
		if(!k)continue; //2026-12-16: 中心格恒为空不进码(紧凑 3^10)
		int nx=x+dx[d]*k,ny=y+dy[d]*k;
		int v;
		if(nx<1||nx>N||ny<1||ny>N)v=2;        //墙: 视同对方棋子(挡)
		else if(bd[nx][ny]==c)v=1;             //己方棋子
		else if(bd[nx][ny]==0)v=0;             //空
		else v=2;                               //对方棋子
		idx+=v*p3;p3*=3;
	}
	return idx;
}
//分析"Q(中心)已按 c 落子"的窗口: five=是否已成五; comps[]=各成五点位置; nc=成五点个数
//注意: 成五点必须落在"无墙且恰有 1 个空格"的含中心 5 连段里
static void patAnalyze(int*w,int&five,int comps[11],int&nc){
	five=0;nc=0;
	for(int i=0;i<11;i++)comps[i]=0;
	for(int i=1;i<=5;i++){ //含中心(idx5)的 5 连段: 起点 i=1..5
		int cz=0,cw=0,z=-1,allc=1;
		for(int j=i;j<i+5;j++){
			if(w[j]==1)continue;
			if(w[j]==0){cz++;z=j;} else cw++; //w[j]==2 墙/对方
		}
		if(cw==0&&cz==0){five=1;return;}  //全为己方: 成五
		if(cw==0&&cz==1&&!comps[z]){comps[z]=1;nc++;} //恰1空+无墙: 成五点
	}
}
static int patType(int idx){
	static int w[11];
	{int t=idx;w[5]=0;for(int i=0;i<11;i++){if(i==5)continue;w[i]=t%3;t/=3;}} //2026-12-16: 紧凑码跳过中心位
	if(w[5]==2)return T_NONE; //中心被对方占: 无落子价值
	if(w[5]==0)w[5]=1;        //假设中心落 c(己方占着时本就视作已落)
	int five,comps[11],nc;
	patAnalyze(w,five,comps,nc);
	if(five)return T_FIVE;
	if(nc>=2)return T_O4;
	if(nc==1)return T_F4;
	//三阶: 补一子
	bool s3=false;
	int f2,c2[11],n2;
	for(int e=0;e<11;e++){
		if(w[e])continue;
		w[e]=1;
		patAnalyze(w,f2,c2,n2);
		w[e]=0;
		if(n2>=2)return T_O3; //补一子成活四/双成五点 -> 活三(跳活三在此被看见)
		if(n2==1)s3=true;
	}
	if(s3)return T_S3;
	//二阶: 补两子
	int f3,c3[11],n3;
	for(int e1=0;e1<11;e1++){
		if(w[e1])continue;
		w[e1]=1;
		for(int e2=e1+1;e2<11;e2++){
			if(w[e2])continue;
			w[e2]=1;
			patAnalyze(w,f3,c3,n3);
			w[e2]=0;
			if(f3||n3>=2){w[e1]=0;return T_O2;} //补两子成五/活四 -> 活二(含跳活二)
		}
		w[e1]=0;
	}
	return T_NONE;
}
static void initPat(){
	if(patInit)return;
	for(int i=0;i<59049;i++)gPatTbl[i]=(unsigned char)patType(i);
	patInit=true;
}
int typeDir(int x,int y,int d,int c){
	initPat();
	if(bd[x][y])return typeDirOld(x,y,d,c); //被占的点没有"落子价值", 保守走旧逻辑
	return gPatTbl[patCode(x,y,d,c)];
}

// ============ 增量模式码缓存 (2026-10-31) ============
// 背景: gprof 实测 typeDir 占整机 CPU 63.6%(每局 335 万次), 全部来自增量评估的落子维护
//   —— evOnPut/evOnUndo 每步要对 40 个邻格 x 双方各重算一次棋型码, 每次都是 11 次 bd 读取+编码。
// 观察: 棋型码本身是"以 Q 为中心、方向 d 的 11 格三进制数"。落一子 P 到 Q 的第 s 格,
//   只是把 Q 的码加上 v*3^(s+5)(v=1 己方 / 2 对方), 与其它 10 位无关。
//   于是维护 40 个邻格只要 80 次整数加法, 免掉 880 次 bd 读取与全部乘法。
// 正确性不变量: 允许"改 bd 但不通知"的代码必须放-收严格配对(vct/wbook 就是),
//   此时码缓存与棋面仍然一致; 任何进入搜索的落子都必须走 evOnPut/evOnUndo。
unsigned short gCode[2][25][25][4];  //gCode[c-1][x][y][d]: 空点 (x,y) 方向 d 对颜色 c 的模式码 (2026-11-25: 去 static)
int gP3Tbl[11]; //2026-12-15: 去 static, 供 eval.cpp 合并循环用
static bool codeOn=false;
static void patCell(int x,int y){
	for(int c=1;c<=2;c++)for(int d=0;d<4;d++)gCode[c-1][x][y][d]=patCode(x,y,d,c);
}
void patRebuildAll(){ //全盘重建(每步一次, ~2 万次 bd 读取, 可忽略)
	initPat();
	gP3Tbl[0]=1;for(int i=1;i<11;i++)gP3Tbl[i]=gP3Tbl[i-1]*3;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(!bd[x][y])patCell(x,y);
	codeOn=true;
}
void patRebuildCell(int x,int y){ //单格重建: 该格刚从"被占"变回"空", 中心位不再可信
	if(!codeOn||bd[x][y])return;
	patCell(x,y);
}
struct PatNb{unsigned char x,y,d;unsigned short w;};
static PatNb gPatNb[25][25][33];
static bool gPatNbInited=false;
static void initPatNb(){
	if(gPatNbInited)return;
	gPatNbInited=true;
	int p3[11];p3[0]=1;for(int i=1;i<11;i++)p3[i]=p3[i-1]*3;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		PatNb*q=gPatNb[x][y];
		for(int d=0;d<4;d++)for(int s=-4;s<=4;s++){
			if(!s)continue;
			int nx=x+dx[d]*s,ny=y+dy[d]*s;
			if(nx<1||nx>N||ny<1||ny>N)continue;
			q->x=(unsigned char)nx;q->y=(unsigned char)ny;q->d=(unsigned char)d;
			q->w=(unsigned short)(s>0?p3[5-s]:p3[4-s]);
			q++;
		}
		q->x=0;q->y=0;q->d=0;q->w=0;
	}
}
void patShift(int x,int y,int c,int sign){
	if(!codeOn)return;
	initPatNb();
	int s1=sign,s2=sign*2;
	for(const PatNb*q=gPatNb[x][y];q->w;q++){
		if(bd[q->x][q->y])continue;
		int w=(int)q->w;
		gCode[c-1][q->x][q->y][q->d]+=s1*w;
		gCode[2-c][q->x][q->y][q->d]+=s2*w;
	}
}
//2026-11-25: typeDirCached 已移到 threat.h 做 inline(每节点约 80 次调用, 跨 TU 无法内联)
int pointType(int x,int y,int c){
	int t=T_NONE;
	for(int d=0;d<4;d++)t=min(t,typeDir(x,y,d,c));
	return t;
}
int doubleType(int x,int y,int c){
	int o3=0,f4=0;
	for(int d=0;d<4;d++){
		int t=typeDir(x,y,d,c);
		if(t==T_O3)o3++;
		if(t==T_O4||t==T_F4)f4++;
	}
	if(f4>=2)return 2;
	if(o3>=2)return 1;
	return 0;
}
//(x,y)八邻域是否有子:任何"落子后成三/成四/成五"的点必然紧贴己方某子
//(连珠是连续的,落子在空点要连成3连以上,至少有一个相邻子),故可作廉价前置剪枝
bool nearStone(int x,int y){
	for(int d=0;d<4;d++)for(int s=-1;s<=1;s+=2){
		int nx=x+dx[d]*s,ny=y+dy[d]*s;
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny])return 1;
	}
	return 0;
}
void genThreats(int c,int minType,vector<pair<int,int> >&v){
	v.clear();
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4); //只扫棋子框+4:威胁点必然贴近已有子
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!nearStone(x,y))continue; //远点不可能成威胁,跳过省掉pointType开销
		int t=pointType(x,y,c);
		if(t<=minType)v.push_back(make_pair(t,x*100+y));
	}
	sort(v.begin(),v.end());
}

// ---------- src_all/tt.cpp ----------
#include<bits/stdc++.h>
using namespace std;

//====================== Zobrist 哈希 ======================
//每个(颜色,坐标)一个64位随机数;整盘 key = 所有棋子Z的异或 ^ 行棋方Z
//异或的自反性让"落子/撤子"只需再异或一次,可在 O(1) 内增量维护
unsigned long long ttZtab[2][25][25];
unsigned long long ttZsideV;  //轮到黑
unsigned long long ttZsideV2; //轮到白
static bool zInit=false;
static void zobInit(){
	if(zInit)return;
	zInit=true;
	//固定种子:同一台机器每次运行哈希序列一致,便于复现 bug
	mt19937_64 rng(0x9E3779B97F4A7C15ULL);
	for(int c=0;c<2;c++)for(int x=0;x<25;x++)for(int y=0;y<25;y++)ttZtab[c][x][y]=rng();
	ttZsideV=rng();
	ttZsideV2=rng();
	//避免出现 0(0 会让"空格异或"与"哈希碰撞"混淆,虽然概率极低)
	for(int c=0;c<2;c++)for(int x=0;x<25;x++)for(int y=0;y<25;y++)if(!ttZtab[c][x][y])ttZtab[c][x][y]=0x123456789ABCDEFULL;
	if(!ttZsideV)ttZsideV=0xFEDCBA987654321ULL;
	if(!ttZsideV2)ttZsideV2=0xABCDEF0123456789ULL;
	if(ttZsideV==ttZsideV2)ttZsideV2^=0xA5A5A5A5A5A5A5A5ULL;
}
unsigned long long ttKey=0;

void ttSyncKey(){
	zobInit();
	unsigned long long k=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
		if(bd[x][y])k^=ttZtab[bd[x][y]-1][x][y];
	//行棋方必须用两个不同随机数区分:同一个棋子布局不可能轮到两方,但 key 里若只用
	//一个 side 位,构造上就区分不了"黑先/白先",而 TT 里存的分是相对行棋方的,
	//一旦混用会把对手视角的分数当自己视角用(实测就是这里出的 hashdesync)
	k^=(pl==1?ttZsideV:ttZsideV2);
	ttKey=k;
}

//====================== 表结构 ======================
struct TTEntry{
	unsigned long long key; //8B full key
	int  val;               //4B
	short mv;               //2B best move x*100+y
	unsigned char dflag;    //1B: flag(2b high)|depth(6b low,0..63)
	unsigned char gen;      //1B generation (aging)
};
static_assert(sizeof(TTEntry)==16, "TTEntry must be 16 bytes");
static vector<TTEntry> tt;
static unsigned long long ttMask=0;
static unsigned char curGen=0;
static bool ttGenKeep(){static bool v=[](){const char*e=getenv("TTGEN");return !e||atoi(e)!=0;}();return v;}
static long long nProbe=0,nHit=0;

void ttInit(int mb){
	zobInit();
	size_t bytes=(size_t)mb*1024*1024;
	size_t n=bytes/sizeof(TTEntry);
	//取 2 的幂,便于用 & 取索引(取模在百万级节点上很贵)
	size_t p=1;while((p<<1)<=n)p<<=1;
	tt.assign(p,TTEntry());
	ttMask=p-1;
	curGen=1;
	nProbe=nHit=0;
}
void ttClear(){
	if(tt.empty())return;
	for(size_t i=0;i<tt.size();i++)tt[i]=TTEntry();
	curGen=1;
	nProbe=nHit=0;
}
//2026-12-09: 跨手复用。不清表, 只把代数 +1: 旧代条目仍可被 ttProbe 命中(key 校验+深度+界限
//的语义与代数无关), 但在 ttStore 里的优先级降到最后一层, 天然实现"旧代逐步淘汰"。
//注意 gen 是 unsigned char, 回绕到 0 时整表会被视为旧代(覆盖策略退化为 always-replace),
//不会产生错误结果, 只是失去新代保护, 所以回绕时钳到 1。
void ttAge(){
	if(tt.empty())ttInit(64);
	curGen++;
	if(curGen==0)curGen=1;
	nProbe=nHit=0;
}
long long ttHits(){return nHit;}
long long ttProbes(){return nProbe;}

//====================== 分数校正 ======================
//WINV=1<<24 是"胜"的基数,score=WINV-ply 表示还在 ply 步内赢。
//同一局面在不同搜索深度下 ply 不同,数值就不同,直接存会互相污染。
//做法:存入时把 ply 抵消掉(存储值表示"从该局面起还需几步"),取出时按当前 ply 还原。
static const int MATE_TH=(1<<24)-2048; //超出此绝对值即视为杀棋分
static inline int toTT(int v,int ply){
	if(v>MATE_TH)return v+ply;
	if(v<-MATE_TH)return v-ply;
	return v;
}
static inline int fromTT(int v,int ply){
	if(v>MATE_TH)return v-ply;
	if(v<-MATE_TH)return v+ply;
	return v;
}

//====================== 读写 ======================
int ttProbe(unsigned long long key,int depth,int alpha,int beta,int ply,int& best){
	if(tt.empty())ttInit(64); //惰性初始化:调用方不必关心初始化时机
	nProbe++;
	TTEntry&e=tt[(size_t)(key&ttMask)];
	if((e.dflag>>6)==0||e.key!=key)return TT_NOVAL;
	nHit++;
	//着法提示:即使深度不够也回填,排序收益是 TT 的主要价值来源
	if(e.mv)best=e.mv;
	int ed=e.dflag&63,ef=e.dflag>>6;
	if(ed<depth)return TT_NOVAL;
	int v=fromTT(e.val,ply);
	if(ef==1)return v;
	if(ef==2&&v>=beta)return v;
	if(ef==3&&v<=alpha)return v;
	return TT_NOVAL;
}

void ttStore(unsigned long long key,int depth,int val,int flag,int best,int ply){
	if(tt.empty())ttInit(64);
	if(depth>63)depth=63;
	if(depth<0)depth=0;
	TTEntry&e=tt[(size_t)(key&ttMask)];
	unsigned char ef=e.dflag>>6;
	//替换策略:空槽/同局面 -> 直接写;
	//不同局面 -> 只有"新深度不低于旧深度-2"才覆盖,防止一次浅层搜索把深层的宝贵结果冲掉
	//(纯 always-replace 在迭代加深里会让好不容易搜到的深层结论反复被打散)
	if(ef==0||e.key==key||depth+2>=(int)(e.dflag&63)||(!ttGenKeep()&&e.gen!=curGen)){
		e.key=key;
		e.val=toTT(val,ply);
		e.mv=(short)best;
		e.dflag=(unsigned char)((flag<<6)|depth);
		e.gen=curGen;
	}
}

// ---------- src_all/vcf.cpp ----------
#include<bits/stdc++.h>
using namespace std;
long long vcfNodes=0;
const int VCF_MAXD=20; //攻击方最多手数
long long vcfNodeCap=400000; //VCF节点上限(可调): 根层攻击检测用默认; 搜索内防守探测用很小值换速度
int firstMv;
bool (*vcfAbortHook)()=0;
int vcfTimeLimit=0;
chrono::steady_clock::time_point vcfT0;
static bool vcfStop(){ //节点计数低频采样:每2048节点才判一次时钟/外部预算
	if(vcfTimeLimit&&chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-vcfT0).count()>vcfTimeLimit)return 1;
	if(vcfAbortHook&&vcfAbortHook())return 1;
	return 0;
}
int winPoint(int c){ //c的成五点,没有返回0
	//缓存可用时走 O(225) 整数比较(原始实现是 225x4 次 typeDir, 相差约 50 倍)
	if(evReady())return winPointCache(c);
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++)
		if(!bd[x][y]&&nearStone(x,y)&&pointType(x,y,c)==T_FIVE)return x*100+y;
	return 0;
}
void genNear(int c,int minType,vector<pair<int,int> >&v){ //只搜有子的邻域,剪掉荒州
	v.clear();
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y])continue;
		int near=0;
		for(int d=0;d<4&&!near;d++)for(int s=-1;s<=1&&!near;s+=2){
			int nx=x+dx[d]*s,ny=y+dy[d]*s;
			if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny])near=1;
		}
		if(!near)continue;
		int t=pointTypeCache(x,y,c); //缓存版: O(1)查表(原始 typeDir 要扫11格)
		if(t<=minType)v.push_back(make_pair(t,x*100+y));
	}
	sort(v.begin(),v.end());
}
int blockPoint(int m,int c){ //m点(已落c)冲四的唯一堵点;活四返回-1;死四返回0
	int x=m/100,y=m%100;
	for(int d=0;d<4;d++){
		int cn=0,cp=0;
		for(int s=1;;s++){int nx=x-dx[d]*s,ny=y-dy[d]*s;if(nx<1||nx>N||ny<1||ny>N||bd[nx][ny]!=c)break;cn++;}
		for(int s=1;;s++){int nx=x+dx[d]*s,ny=y+dy[d]*s;if(nx<1||nx>N||ny<1||ny>N||bd[nx][ny]!=c)break;cp++;}
		if(cn+cp+1!=4)continue;
		int nx1=x-dx[d]*(cn+1),ny1=y-dy[d]*(cn+1),nx2=x+dx[d]*(cp+1),ny2=y+dy[d]*(cp+1);
		bool o1=nx1>=1&&nx1<=N&&ny1>=1&&ny1<=N&&!bd[nx1][ny1];
		bool o2=nx2>=1&&nx2<=N&&ny2>=1&&ny2<=N&&!bd[nx2][ny2];
		if(o1&&o2)return -1; //活四
		if(o1)return nx1*100+ny1;
		if(o2)return nx2*100+ny2;
		return 0; //死四
	}
	return 0;
}
int compoundWin(int m,int c){ //m落c是否【不可解】:双四/四三(双三不算!见下)
	//无禁手下双三只是强威胁,不是强制胜:对手可以冲四反先,逼我方先堵,
	//双三的活三链就断了。只有"两个四"(两头都成五)与"四+活三"(四必被堵,活三随即成活四)不可解。
	//历史bug:把双三也算即时胜 -> 验证器测出72%的"必胜"声明是假的,引擎自以为赢乱下
	int f4=0,o3=0;
	for(int d=0;d<4;d++){
		int t=typeDir(m/100,m%100,d,c);
		if(t==T_O4||t==T_F4)f4++;
		if(t==T_O3)o3++;
	}
	return f4>=2||(f4>=1&&o3>=1);
}
bool vcf(int att,int dep){
	if(++vcfNodes>vcfNodeCap||dep>VCF_MAXD)return 0;
	//每个节点做全盘成五点扫描(winPoint是O(225x4)),必须能被打断:
	//否则中局一个根层VCF探测就能吃掉整步时间(历史bug:导致searchBest返回0=无着法)
	if((vcfNodes&2047)==0&&vcfStop())return 0;
	int w=winPoint(att);
	if(w){ //att成五
		if(dep==0)firstMv=w;
		return 1;
	}
	if(winPoint(3-att))return 0; //def成五,att解不了
	vector<pair<int,int> >v;
	genNear(att,T_O3,v);
	for(int i=0;i<v.size();i++){
		int t=v[i].first,m=v[i].second;
		if(compoundWin(m,att)){ //双四/四三/双三,无解
			if(dep==0)firstMv=m;
			return 1;
		}
		if(t==T_O3)continue; //纯活三不进冲四链
		bd[m/100][m%100]=att; evOnPut(m/100,m%100);
		if(winPoint(3-att)){ //def有成五,此线失败
			bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
			continue;
		}
		if(t==T_O4){ //活四,两头堵不过来
			bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
			if(dep==0)firstMv=m;
			return 1;
		}
		int bp=blockPoint(m,att);
		if(bp<=0){ //该方向其实是死四/无堵点:不是真冲四,此线放弃
			bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
			continue;
		}
		bd[bp/100][bp%100]=3-att; evOnPut(bp/100,bp%100);
		bool ok=vcf(att,dep+1);
		bd[bp/100][bp%100]=0; evOnUndo(bp/100,bp%100,3-att);
		bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
		if(ok){
			if(dep==0)firstMv=m;
			return 1;
		}
	}
	return 0;
}
bool vcfWin(int c,int&winmv,int timeMs){
	NnuePauseGuard _nnPause; //2026-12-19: VCF不读NNUE评估, 跳过累加器更新(收手后盘面复原, 累加器仍一致)
	vcfNodes=0;firstMv=0;vcfTimeLimit=timeMs;
	vcfT0=chrono::steady_clock::now();
	bool ok=vcf(c,0);
	winmv=ok?firstMv:0;
	return ok;
}

// ---------- src_all/vct.cpp ----------
#include<bits/stdc++.h>
using namespace std;

//VCT(连续活三/冲四强制胜)求解器 —— 2026-10-28 按参考实现重写
//
//设计来源: mamammy/gomoku 的 vct.c(vct_black / vct_white 双函数互递归)。
//与旧版的三处本质区别:
//  1. 旧版防守点靠 genDefenses 猜(堵两端+外延+对方冲四/活三), 漏一类防守就误判必胜。
//     新版防守侧【全邻域枚举】: 包围框内所有紧贴棋子的空点逐个试, 不猜。
//  2. 旧版用 compoundWin 把双三/四三直接判胜, 是 72% 假杀的主因。新版一切结论都靠
//     防守方"找不到任何一手能挡住"来证明, 不做棋型层面的直接判胜(成五/活四除外, 那两条
//     可以纯几何证明: 活四有两个成五点, 防守方只能占一个)。
//  3. 旧版深度/预算耗尽时返回"挡住"(ok=0 -> 判负)与"挡不住"混用, 会虚报。新版一律
//     保守返回"证明不了胜", 宁可漏杀不虚报。
//
//为什么全枚举还跑得动: 防守方逐点试时, 先用 attImmediateWin() 做一次廉价过滤 ——
//落完这一手如果攻击方还有成五/活四/双四的点, 这个防守点必然无效, O(空点×4方向) 即可
//否掉, 不进递归。真正需要递归的只有"确实掐掉了立即胜"的那 1~3 个点。

long long vctNodes=0;
static int gVctD=0;   //VCTD=1 打印搜索树(诊断用)
static int gMaxD=15;   //当前层上限(被迭代加深逐层改写)
static int gBaseD=-1;   //基深, 首次调用从环境变量读一次            //攻防总手数上限(约 7 个攻击回合), 环境变量 VCTMAXD 可调
static long long gMaxN=4000000; //节点上限
static bool gAbort=0;
static chrono::steady_clock::time_point vt0;
static int vtimeLimit=0;
static int gDepthReached=0;     //实际搜到的层数, 调试用

static bool vtimeUp(){
	if(!vtimeLimit)return 0;
	return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-vt0).count()>vtimeLimit;
}
//统一预算闸门: 返回1表示必须中止
static inline void vd(int dep,const char*fmt,int a,int b){
	if(!gVctD)return;
	for(int i=0;i+1<dep;i++)fputc(' ',stderr);
	fprintf(stderr,fmt,a,b);fputc('\n',stderr);
}
static inline bool budget(){
	if(++vctNodes>gMaxN){gAbort=1;return 1;}
	if((vctNodes&1023)==0&&vtimeUp())gAbort=1;
	return gAbort;
}

//att 当前是否还有"立即强制胜"的点。返回该点(1..)或 0。
//只用于防守方剪枝: 有 -> 这个防守点白下了, 不必递归。
//认定标准刻意保守: 只认 成五 / 活四 / 双四, 这三类可以纯几何证明必杀。
//att 当前是否已有"立即取胜"的手段(成五/活四/双冲四)。返回该点(1..)或 0。
//2026-12-02: 实现搬到 eval.cpp 的 evImmediateWin(): 单趟包围框扫描, 不分配 vector、不排序,
//且把原来的 winPoint() 全盘扫描并进同一趟(五点由 evFiveCnt 增量维护, O(1))。判定集合未变。
static int attImmediateWin(int att){
	return evImmediateWin(att);
}

static bool vAtk(int att,int dep,int& mv); //攻击方: 找一着能杀, 返回1并置mv
static bool vDefOk(int att,int dep);       //防守方: 存在一手能挡住, 返回1

//攻击方节点。只走威胁手(活三以上), 这与"连续威胁"的定义一致, 宽度天然是 1~5。
static bool vAtk(int att,int dep,int& mv){
	mv=0;
	if(budget())return 0;
	int five=winPoint(att);
	if(five){mv=five;return 1;}          //直接成五
	if(winPoint(3-att))return 0;         //对手已有成五点: 这条链早就断了
	if(dep>=gMaxD)return 0;
	vector<pair<int,int> >cand;
	genThreatsCache(att,T_O3,cand);           //已按威胁等级降序
	vd(dep,"vAtk dep=%d cand=%d",dep,(int)cand.size());
	if(cand.empty())return 0;
	//对手若有冲四(反先), 攻击方必须先堵。只有"堵点本身也是威胁手"才能续链。
	vector<pair<int,int> >d4;
	genThreatsCache(3-att,T_F4,d4);
	if(!d4.empty()){
		vector<int>need;
		for(size_t i=0;i<d4.size();i++){
			int bp=blockPoint(d4[i].second,3-att);
			if(bp>0)need.push_back(bp);
		}
		//2026-12-02 修正: 原实现对全部候选施加"必须是对手冲四堵点"的过滤, 把冲四/活四候选
		//也一起删掉 -> 对手恰有冲四时, 我方本已成立的冲四连杀被整条砍断。实测 601 局面中
		//"VCF 检出而 VCT 检不出"的 28 个主要由此造成。逻辑上冲四/活四强制对手应招, 对手
		//没有机会兑现他自己的冲四, 因此 T_O4/T_F4 候选必须无条件保留, 过滤只作用于活三候选。
		vector<pair<int,int> >keep;
		for(size_t i=0;i<cand.size();i++){
			if(cand[i].first<=T_F4){keep.push_back(cand[i]);continue;} //冲四/活四: 强制手, 不过滤
			for(size_t j=0;j<need.size();j++)if(cand[i].second==need[j]){keep.push_back(cand[i]);break;}
		}
		cand=keep;
		if(cand.empty())return 0;         //被迫去堵, 且堵点不造威胁 -> 链断
	}
	for(size_t i=0;i<cand.size();i++){
		int m=cand[i].second;
		if(cand[i].first==T_O4){mv=m;return 1;} //活四必杀, 无需再证
		bd[m/100][m%100]=att; evOnPutLite(m/100,m%100);
		bool win=0;
		if(!winPoint(3-att)){             //不能送对手成五
			if(!vDefOk(att,dep+1))win=1;
		}
		bd[m/100][m%100]=0; evOnUndoLite(m/100,m%100,att);
		if(win){mv=m;return 1;}
		if(gAbort)return 0;
	}
	return 0;
}

//防守方节点。要求: 存在一手, 使攻击方再也杀不动。
//候选 = 包围框外扩1内所有紧贴棋子的空点(全枚举, 不猜)。
static bool vDefOk(int att,int dep){
	int def=3-att;
	if(budget())return 1;                 //预算耗尽按"能挡住"处理: 保守, 不虚报胜
	if(winPoint(def))return 1;            //防守方自己能成五 -> 反杀
	if(dep>=gMaxD)return 1;               //深度到顶按"能挡住": 同样保守
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	int tried=0;
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!nearStone(x,y))continue;
		tried++;
		bd[x][y]=def; evOnPutLite(x,y);
		bool ok=0;
		//2026-12-02 修正(关键): 原写成 if(winPoint(def))ok=1; 即"防守方下一手能成五"就
		//算挡住。但落完防守子后轮到【攻击方】走, 攻击方的冲四/活四会先兑现, 防守方那个
		//"下一手成五"根本轮不到 -> 大量真实杀棋被误判成"挡得住", 这正是 VCT 检出数低于
		//VCF 的根因(601 局面实测: 仅 VCF 检出 28 个)。反杀只能由【这一手真的连五】成立。
		if(win(x,y))ok=1;                 //这一手直接连五 -> 真反杀
		else if(!attImmediateWin(att)){   //确实掐掉了攻击方的立即胜, 才值得递归
			int mv;
			if(!vAtk(att,dep+1,mv))ok=1;
		}
		bd[x][y]=0; evOnUndoLite(x,y,def);
		if(ok){vd(dep,"vDef dep=%d 挡在#%d",dep,tried);return 1;}
		if(gAbort)return 1;
	}
	vd(dep,"vDef dep=%d 全试完(%d手) 挡不住",dep,tried);
	return 0;                             //所有防守点都挡不住 -> 攻击成立
}

//c 方是否存在 VCT 必胜。winmv 返回第一手(x*100+y)。
bool vctWin(int c,int timeMs,int& winmv){
	NnuePauseGuard _nnPause; //2026-12-19: VCT不读NNUE评估, 跳过累加器更新(收手后盘面复原, 累加器仍一致)
	winmv=0;
	vctNodes=0;gAbort=0;gDepthReached=0;
	vtimeLimit=timeMs;
	vt0=chrono::steady_clock::now();
	{static int inited=0;if(!inited){inited=1;const char*e=getenv("VCTD");gVctD=e?atoi(e):0;}}
	if(gBaseD<0){ //基深只在首调用定一次, 之后不再被迭代层数污染
		const char*e=getenv("VCTMAXD");
		gBaseD=e?atoi(e):15;
		if(gBaseD<3)gBaseD=3;
	}
	syncBBox();
	//2026-11-01: 缓存守卫。vct 内部会频繁改 bd, 必须让评估缓存在搜索期间保持一致,
	//否则 vcf.cpp 的 winPoint() 走 winPointCache 会读到落子前的旧值 -> 假杀。
	//若调用方(搜索根层)已经 evRebuild 过, 沿用; 若是独立调用(测试/工具), 自己建、自己失效,
	//保证退出后不把别的模块的脏缓存"激活"。
	struct EvGuard{
		bool restore;
		EvGuard():restore(!evReady()){ if(restore)evRebuild(); }
		~EvGuard(){ if(restore)evInvalidate(); }
	} guard;
	int maxd=gBaseD,mv=0;
	//迭代加深: 3,5,7... 浅层先抓短杀, 慢杀留给深层。与参考实现一致。
	for(int d=3;d<=maxd;d+=2){
		gMaxD=d;                          //本轮上限(注意别写回循环条件用的变量)
		if(vAtk(c,0,mv)){winmv=mv;return 1;}
		if(gAbort)break;
		gDepthReached=d;
	}
	return 0;
}

// ---------- src_all/wbook.cpp ----------
#include<bits/stdc++.h>
using namespace std;
AntiBookStat antiStat={0,0,0};

// ---------- src_all/opening.cpp ----------
#include<bits/stdc++.h>
using namespace std;

OpeningBook OB;

void OpeningBook::initZob(){ //固定种子,保证不同进程/不同次运行生成同一张表(库文件可复现)
	mt19937_64 rng(20261025ULL);
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)for(int c=1;c<=2;c++)
		z[x][y][c]=rng();
}

unsigned long long OpeningBook::hashBoard()const{
	unsigned long long h=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(bd[x][y])h^=z[x][y][bd[x][y]];
	return h;
}

int OpeningBook::query(int&score)const{
	unsigned long long h=hashBoard();
	//tb按hash有序(load/add后保持),二分查找
	int lo=0,hi=(int)tb.size()-1;
	while(lo<=hi){
		int mid=(lo+hi)/2;
		if(tb[mid].first==h){score=tb[mid].second.second;return tb[mid].second.first;}
		if(tb[mid].first<h)lo=mid+1;else hi=mid-1;
	}
	return 0;
}

void OpeningBook::add(unsigned long long h,int mv,int score){
	//覆盖旧值:找同hash替换,否则插入保持有序
	int lo=0,hi=(int)tb.size()-1;
	while(lo<=hi){
		int mid=(lo+hi)/2;
		if(tb[mid].first==h){tb[mid].second=make_pair(mv,score);return;}
		if(tb[mid].first<h)lo=mid+1;else hi=mid-1;
	}
	tb.insert(tb.begin()+lo,make_pair(h,make_pair(mv,score)));
}

bool OpeningBook::load(const string&path){
	ifstream fin(path.c_str());
	if(!fin)return 0;
	tb.clear();
	string line;
	while(getline(fin,line)){
		if(line.empty()||line[0]=='#')continue;
		istringstream ss(line);
		unsigned long long h;int mv,sc;
		if(ss>>h>>mv>>sc)tb.push_back(make_pair(h,make_pair(mv,sc)));
	}
	sort(tb.begin(),tb.end()); //统一按hash排序
	return 1;
}

bool OpeningBook::save(const string&path)const{
	ofstream fout(path.c_str());
	if(!fout)return 0;
	fout<<"# self-verified forced-kill opening book\n";
	fout<<"# format: <zobrist> <move(x*100+y)> <engine_score>\n";
	for(int i=0;i<(int)tb.size();i++)
		fout<<tb[i].first<<" "<<tb[i].second.first<<" "<<tb[i].second.second<<"\n";
	return 1;
}

//加载着法序列文本库:每行一条完整路线, "x,y x,y ..." (1-based)
//对每个前缀 p 记录其后继着法, 同前缀出现多个后继时按频次取最多者。
//hash 用增量 XOR 维护: 本类的 hashBoard 只做纯异或, 与落子顺序无关, 所以可以边走边算。
bool OpeningBook::loadSequences(const string&path,bool append){
	ifstream fin(path.c_str());
	if(!fin)return 0;
	initZob();
	//append 模式: 先记下已有局面, 新库只有在该局面【不存在】时才补充
	set<unsigned long long> exist;
	if(append)for(size_t i=0;i<tb.size();i++)exist.insert(tb[i].first);
	map<unsigned long long,map<int,int> >acc; //hash -> (move -> 次数)
	string line;int nSeq=0;
	while(getline(fin,line)){
		if(line.empty()||line[0]=='#')continue;
		vector<pair<int,int> >seq;
		istringstream ss(line);
		string tok;
		while(ss>>tok){
			int x=0,y=0;
			if(sscanf(tok.c_str(),"%d,%d",&x,&y)!=2)continue;
			if(x<1||x>N||y<1||y>N)continue;
			seq.push_back(make_pair(x,y));
		}
		if(seq.size()<2)continue;
		nSeq++;
		unsigned long long h=0;
		for(int i=0;i<(int)seq.size();i++){
			int x=seq[i].first,y=seq[i].second;
			int c=(i%2)+1; //序列第 0 手是黑, 交替
			//本前缀局面下的"下一手"入库(最后一手没有下一手,跳过)
			if(i+1<(int)seq.size()){
				int nx=seq[i+1].first,ny=seq[i+1].second;
				acc[h][nx*100+ny]++;
			}
			h^=z[x][y][c];
		}
	}
	if(!append)tb.clear();
	for(map<unsigned long long,map<int,int> >::iterator it=acc.begin();it!=acc.end();++it){
		if(append&&exist.count(it->first))continue; //已有(更可信的)条目优先
		int bestMv=0,bestCnt=-1;
		for(map<int,int>::iterator j=it->second.begin();j!=it->second.end();++j)
			if(j->second>bestCnt){bestCnt=j->second;bestMv=j->first;}
		tb.push_back(make_pair(it->first,make_pair(bestMv,bestCnt)));
	}
	sort(tb.begin(),tb.end());
	cerr<<"[book] "<<path<<" 路线 "<<nSeq<<" 条 -> "<<tb.size()<<" 个局面"<<(append?" (合并)":"")<<endl;
	return 1;
}

// ---------- src_all/rawpolicy.cpp ----------
// Raw-board policy CNN inference (C++ port of self-created PolicyCNN).
// Input: 3x15x15 planes (ch0=stm stones, ch1=opp stones, ch2=0).
// 4 conv3x3+ReLU layers of CH channels (dynamic from weights), then 1x1 head -> 225 logits.
// Weights folded with BatchNorm, exported by export_rawpolicy.py.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifdef _WIN32
extern "C" unsigned long GetModuleFileNameA(void*, char*, unsigned long);
#endif

namespace {
struct Conv {
    int oc, ic, kh, kw;
    std::vector<float> w; // [oc][ic][kh][kw]
    std::vector<float> b; // [oc]
    bool ok;
    Conv():oc(0),ic(0),kh(0),kw(0),ok(false){}
};
static std::vector<Conv> gC;
static bool gTried=false;

static bool loadWeights(){
    if(gTried) return gC.size()==5;
    gTried=true;
    const char* env=getenv("RAWPOLFILE");
    char buf[1024];
    const char* path=env?env:"rawpolicy_w_96c3_s2.bin";
    if(!env){
#ifdef _WIN32
        unsigned long n=GetModuleFileNameA(0,buf,1024);
        if(n>0&&n<1024){char* s=strrchr(buf,'\\');if(s){s[1]=0;strcat(buf,"rawpolicy_w_96c3_s2.bin");path=buf;}}
#endif
    }
    FILE* f=fopen(path,"rb");
    if(!f) return false;
    for(int L=0;L<5;L++){
        Conv c;
        if(fread(&c.oc,4,1,f)!=1||fread(&c.ic,4,1,f)!=1||
           fread(&c.kh,4,1,f)!=1||fread(&c.kw,4,1,f)!=1){fclose(f);return false;}
        c.w.resize((size_t)c.oc*c.ic*c.kh*c.kw);
        c.b.resize(c.oc);
        if(fread(c.w.data(),4,c.w.size(),f)!=c.w.size()||
           fread(c.b.data(),4,c.b.size(),f)!=c.b.size()){fclose(f);return false;}
        c.ok=true;
        gC.push_back(c);
    }
    fclose(f);
    return gC.size()==5;
}

// conv3x3 with pad=1 + ReLU, input in[Cin][225], output out[Cout][225]
// Equivalent fast version: weight-outer contiguous interior accumulation (13x13) + separate border.
static void conv3(const Conv& c,const float* in,float* out){
    const int S=N*N;
    const int LO=1,HI=N-2,LEN=HI-LO+1;
    for(int oc=0;oc<c.oc;oc++){
        const float* W=&c.w[(size_t)oc*c.ic*9];
        const float bias=c.b[oc];
        float* oo=&out[oc*S];
        for(int i=0;i<S;i++) oo[i]=bias;
        for(int ic=0;ic<c.ic;ic++){
            const float* win=&in[ic*S];
            for(int ky=0;ky<3;ky++)for(int kx=0;kx<3;kx++){
                const float wv=W[ic*9+ky*3+kx];
                const int dy=ky-1,dx2=kx-1,off=dy*N+dx2;
                // interior 13x13 contiguous
                for(int oy=LO;oy<=HI;oy++){
                    const float* src=win+oy*N+off+LO;
                    float* dst=oo+oy*N+LO;
                    for(int t=0;t<LEN;t++) dst[t]+=wv*src[t];
                }
                // border rows
                for(int oy=0;oy<N;oy++){
                    const int yy=oy+dy;
                    if(yy<0||yy>=N) continue;
                    const float* row=win+yy*N;
                    if(oy>=LO&&oy<=HI){
                        int xx=dx2; if(xx>=0&&xx<N) oo[oy*N]+=wv*row[xx];
                        xx=(N-1)+dx2; if(xx>=0&&xx<N) oo[oy*N+(N-1)]+=wv*row[xx];
                    }else{
                        for(int ox=0;ox<N;ox++){
                            int xx=ox+dx2;
                            if(xx>=0&&xx<N) oo[oy*N+ox]+=wv*row[xx];
                        }
                    }
                }
            }
        }
        for(int i=0;i<S;i++) if(oo[i]<0.0f) oo[i]=0.0f;
    }
}
} // namespace

bool rawPolicyRoot(int stm,float out[],int last){
    if(stm<1||stm>2) return false;
    if(!loadWeights()) return false;
    const int S=N*N;
    // channel counts come from the loaded weight file (48/96/128 all work)
    int c1=gC[0].oc, c2=gC[1].oc, c3=gC[2].oc, c4=gC[3].oc;
    static std::vector<float> a0,a1,a2,a3,a4;
    a0.assign(3*S,0.0f); a1.assign(c1*S,0.0f); a2.assign(c2*S,0.0f);
    a3.assign(c3*S,0.0f); a4.assign(c4*S,0.0f);
    for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
        int i=(x-1)*N+(y-1);
        if(bd[x][y]==stm) a0[i]=1.0f;                // ch0: stm stones
        else if(bd[x][y]) a0[S+i]=1.0f;              // ch1: opp stones
    }
    int lx=last/100,ly=last%100;
    if(1<=lx&&lx<=N&&1<=ly&&ly<=N) a0[2*S+(lx-1)*N+(ly-1)]=1.0f; // ch2: last move
    conv3(gC[0],a0.data(),a1.data());
    conv3(gC[1],a1.data(),a2.data());
    conv3(gC[2],a2.data(),a3.data());
    conv3(gC[3],a3.data(),a4.data());
    // head 1x1 conv (c4 -> 1)
    const Conv& h=gC[4];
    for(int i=0;i<S;i++){
        float s=h.b[0];
        for(int ic=0;ic<c4;ic++) s+=h.w[ic]*a4[ic*S+i];
        out[i]=s;
    }
    return true;
}

// ---------- src_all/search.cpp ----------
#include<bits/stdc++.h>
static float gRootPol[225];
static bool gRootPolOn=false;
static int gPolShallowDep=[](){const char*e=getenv("POLSHALLOW");return e?atoi(e):2;}();
static int gPolKeepOn=[](){const char*e=getenv("POLKEEP");return e?atoi(e):1;}(); //2026-12-24 3bat90j A29:B50:D11 p=0.012, POLKEEP=0 off
static double gPolKeepT=[](){const char*e=getenv("POLKEEPT");return e?atof(e):-2.0;}();
using namespace std;
#ifdef _WIN32
#include<process.h>
#else
#include<unistd.h>
#endif
long long sNodes=0;
int lastDepth=0;
//搜索内防守VCF: 每步的检测配额(每次检测只给 4000 节点, 约 0.2ms)
int defVcfLeft=0,defVcfUsed=0,defVcfHit=0;
long long svVcfUs=0; //搜索内VCF检测累计耗时(us), 性能诊断用
int baseStones=0; //根局面子数,用于搜索中的盘面一致性校验
static vector<pair<int,int> > gQMovePool[300]; //2026-12-15: 静搜按 ply 复用的着法缓冲(静搜占节点98%, 免每节点堆分配)
vector<int> rootBan; //根层降权点(调用方填,搜索结束后应清空)
//落子/撤子:同时增量维护 Zobrist 哈希(异或的自反性,O(1))
//必须与 bd/pl 的修改严格配对,否则哈希与盘面脱节,TT 会读到别的局面的分数
//side 项:落子使行棋方翻转,所以 S[pl] 与 S[3-pl] 都要异或掉(异或自反,撤子同理)
static inline unsigned long long sideZ(int p){return p==1?ttZsideV:ttZsideV2;}
static inline void sPut(int x,int y){
	ttKey^=ttZtab[pl-1][x][y]^sideZ(pl)^sideZ(3-pl);
	put(x,y);
	evOnPut(x,y); //增量评估: 只重算周围32格(2026-10-30)
}
static inline void sUndo(int x,int y){
	bd[x][y]=0;
	evOnUndo(x,y,3-pl); //注意: put() 内部已把 pl 翻成对手, 刚下的那方是 3-pl(颜色传错会让模式码缓存整盘错乱)
	ttKey^=ttZtab[2-pl][x][y]^sideZ(pl)^sideZ(3-pl); //此刻 pl 尚未翻转,取的是刚下的那方(与原式等价)
	pl=3-pl;
}
//2026-12-16: 静搜懒更新。quiesce 子节点若 TT 直接命中返回, 根本不会读评估缓存,
//所以落子时只动棋盘/哈希, 等真正要读缓存(stand-pat/成五计数)前再补 evOnPut; 撤销同理。
static unsigned char qEvDone[600]; //该 ply 的 pending 落子是否已补过评估增量
static short qMvX[600],qMvY[600];
static inline void qEnsure(int ply){
	if(qEvDone[ply])return;
	qEvDone[ply]=1;
	evOnPut(qMvX[ply],qMvY[ply]);
}
static inline void qPutLazy(int x,int y){
	ttKey^=ttZtab[pl-1][x][y]^sideZ(pl)^sideZ(3-pl);
	put(x,y); //同 sPut 去掉 evOnPut
}
static inline void qUndoEv(int x,int y){
	bd[x][y]=0;
	evOnUndo(x,y,3-pl);
	ttKey^=ttZtab[2-pl][x][y]^sideZ(pl)^sideZ(3-pl);
	pl=3-pl;
}
static inline void qUndoNoEv(int x,int y){
	bd[x][y]=0;
	ttKey^=ttZtab[2-pl][x][y]^sideZ(pl)^sideZ(3-pl);
	pl=3-pl;
}
//必胜分基数:必须远大于任何静态评估(评估已钳制在±1e6),否则"有杀"与"大优"分不开
const int WINV=1<<24;
const int INF=1<<29;
long long nodeLimit=1;
int timeLimit=0,layerLimit=0;
//2026-11-25: 提成环境变量开关(QMAX/QNODE), 原值10/300; 2026-12-02 实测 QNODE=200 十局面 mv/score 逐值不变且 dep6/dep7 省 10~12%, 故默认改 200
const int QMAX=[]()->int{const char*e=getenv("QMAX");if(!e)return 10;int k=atoi(e);return k<2?2:k;}(); //quiescence ply上限:活三链超过此深度按静态分收手
const long long QNODE=[]()->long long{const char*e=getenv("QNODE");if(!e)return 200;long long k=atoll(e);return k<20?20:k;}(); //quiescence单树节点配额:每个主搜索叶子的静搜独立限额
//2026-12-02: QDEO3=1 时静搜只收"冲四"级威胁, 不再收活三(默认关, 行为与原来逐字一致)
static bool qdeo3(){ static bool v=(getenv("QDEO3")!=NULL); return v; }
//(活三链树宽且深,无配额时一个着法能吃光整层预算->迭代加深每层都超时->searchBest返回0)
long long qNodes=0;
chrono::steady_clock::time_point t0,lt0; //t0=全局起点(总预算),lt0=层起点(层预算)
//2026-11-25: 时钟降频【试过并已回退】。教训必须留着:
//用 static 变量缓存"上次读钟结果"会跨层/跨搜索残留 —— 某层超时后 last=true, 下一层开始后
//前 255 次调用直接返回 true, layerUp() 立刻为真, 于是每层只搜完第一个候选就 break,
//固定深度测试完全看不出来(层预算宽松时不触发), 但 100ms 实战对局 19:0 全崩。
//要做对必须把缓存与 lt0/t0 绑定重置; 而收益实测只有约 1%, 不值得这层风险。保持直接读钟。
static bool budgetTimeUp=false,budgetLayerUp=false;
static bool timeUp(){
	if(budgetTimeUp)return true; //2026-12-16: 节点上限耗尽时也算超时, 否则根层把"秒返"的空转层当完整层
	if(!timeLimit)return 0;
	return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t0).count()>timeLimit;
}
static bool layerUp(){
	if(!layerLimit)return 0;
	return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-lt0).count()>layerLimit;
}
static bool budgetOut(){
	//2026-12-16: 时钟降频: 每 64 次 budgetOut 才读一次钟(每个节点原要读 2 次 steady_clock)
	//2026-12-16 修复: 超时必须锁存, 否则到期后 64 次里仍有 63 次返回 false, 搜索会超时几百毫秒(Botzone TLE)
	//2026-12-16 修复2: 节点上限也锁存进 budgetTimeUp —— 以前到上限后内层全秒返, 根层仍当 complete=1
	//继续加深(每层空转), 3s/8s 档撞 3M 节点后一路空转到深度上限, 选出垃圾着法还提前落子.
	if(sNodes>=nodeLimit){budgetTimeUp=true;return true;}
	if(budgetTimeUp||budgetLayerUp)return true;
	static unsigned long long clkCtr=0;
	if((++clkCtr&63)==0){
		if(timeUp()){budgetTimeUp=true;return true;}
		if(layerUp()){budgetLayerUp=true;return true;}
	}
	return false;
}
//search/quiesce是min-max相对视角(当前行棋方),evaluate是黑方绝对分,必须转换
static int relEval(int ply){
	return evalStm(pl,ply);
}
//威胁着法入池。defMin:对方威胁的收捕下限(主搜索用T_O3,静搜用T_F4)
//2026-10-30: 全部改读增量评估缓存(genThreatsCache/pointVal O(1)查表),
//不再每节点做"全盘扫描×typeDir"的重计算,语义与原版完全一致
static unsigned int seenStamp[25][25];
static unsigned int seenCur=0;
static unsigned int newSeenStamp(){ if(++seenCur==0){ memset(seenStamp,0,sizeof seenStamp); seenCur=1; } return seenCur; }
static void addThreatMoves(vector<pair<int,int> >&v,unsigned int sc,int defMin){
	static vector<pair<int,int> >t,t2; //2026-12-15: 复用缓冲, 免每节点两次堆分配; 同时合并双方扫描为一趟
	genThreatsPairCache(pl,T_O3,defMin,t,t2); //t=己方活三以上, t2=对方威胁(必堵/可防)
	for(int i=0;i<(int)t.size();i++){
		int m=t[i].second;
		if(seenStamp[m/100][m%100]==sc)continue;
		seenStamp[m/100][m%100]=sc;
		int x=m/100,y=m%100;
		v.push_back(make_pair(pointVal(x,y,pl)+pointVal(x,y,3-pl)*9/10,m));
	}
	//2026-12-15: 删掉原双威胁全盘扫描块(注释早已说明冗余: D3/43/D4 点单方向必 <=T_O3, 已被上面收进)
	for(int i=0;i<(int)t2.size();i++){
		int m=t2[i].second;
		if(seenStamp[m/100][m%100]==sc)continue;
		seenStamp[m/100][m%100]=sc;
		int x=m/100,y=m%100;
		v.push_back(make_pair(pointVal(x,y,pl)+pointVal(x,y,3-pl)*9/10,m));
	}
}
//搜索宽度:环境变量 WIDTH 覆盖,默认 10。窄宽度换深度是对冲实验的开关。
//2026-11-06:调试开关挪出搜索热路径,原写法每节点两次 getenv(字符串查找)
static bool sdbgOn(){static bool v=getenv("SDBG")!=NULL;return v;}
static int movWidth(){
	static int w=[](){
		const char*e=getenv("WIDTH");
		int x=e?atoi(e):10;
		if(x<1)x=1; if(x>40)x=40;
		return x;
	}();
	return w;
}
//2026-11-11:固定对照尺子判定。PROFILE=base 必须走旧版邻域排序,否则尺子会动。
static bool baseProfile(){static bool v=[](){const char*p=getenv("PROFILE");return p&&strcmp(p,"base")==0;}();return v;}
//2026-12-09 tier1: 对齐 Rapfi AB 三项增强(渴望窗 / killer+history / 唯一应手延长)
//均可单独关闭: ASPIR=0 / ORDK=0 / ONEEXT=0; 关闭时走原路径, 逐字等价。
static bool aspirOn(){static bool v=[](){const char*e=getenv("ASPIR");return e&&atoi(e)!=0;}();return v;} //2026-12-09 30j no gain -> default OFF
static bool ordkOn(){static bool v=[](){const char*e=getenv("ORDK");return e&&atoi(e)!=0;}();return v;} //2026-12-09: 30-jue 12:17 weak -> default OFF (ORDK=1 to enable)
static bool oneExtOn(){static bool v=[](){const char*e=getenv("ONEEXT");return e&&atoi(e)!=0;}();return v;} //2026-12-09 30j 11:18 weak -> default OFF
static int fourXtMaxPly(){static int v=[]()->int{const char*e=getenv("FOURXT");if(!e)return 20;int k=atoi(e);return k<0?0:k;}();return v;} //2026-12-19 FOURXT: default 20 (0=off), forcing four move keeps depth
static int lmrOn(){static int v=[]()->int{const char*e=getenv("LMR");int k=e?atoi(e):1;return k<0?0:k;}();return v;} //2026-12-15: 晚着法削减深度; 默认 1, LMR=0 关
static int lmrMinDep(){static int v=[]()->int{const char*e=getenv("LMRMIN");int k=e?atoi(e):3;return k<1?1:k;}();return v;} //2026-12-15: LMR 生效的最小深度(默认3)
static int rfpMaxDep(){static int v=[]()->int{const char*e=getenv("RFPDEP");int k=e?atoi(e):2;return k<1?1:k;}();return v;} //2026-12-15: RFP 生效的最大深度(默认2)
static int rfpMargin(){static int v=[]()->int{const char*e=getenv("RFP");int k=e?atoi(e):1500;return k<0?0:k;}();return v;} //2026-12-15: reverse futility pruning 每层余量; 默认 1500, RFP=0 关
static int lmpMin(){static int v=[]()->int{const char*e=getenv("LMP");if(!e)return 6;int k=atoi(e);return k<0?0:k;}();return v;} //2026-12-18 LMP: skip moves with index>=LMP when dep<=LMPDEP (default 6 on, LMP=0 off)
static int lmpDep(){static int v=[]()->int{const char*e=getenv("LMPDEP");int k=e?atoi(e):2;return k<1?1:k;}();return v;}
static int minStartDep(){static int v=[]()->int{const char*e=getenv("MINDEP");int k=e?atoi(e):5;if(k<2)k=2;if(k>8)k=8;return k;}();return v;} //2026-12-18 MINDEP: first ID iteration depth (default 5, adopted; MINDEP=2 restores old shallow-start)
static bool lmrExOn(){static bool v=[](){const char*e=getenv("LMREX");return !e||atoi(e)!=0;}();return v;} //2026-12-18 LMREX: exempt four-creating moves from LMR (default on, LMREX=0 off)
static int hMv[2526]; //history: x*100+y -> 剪枝累计分
static int kMv0[256],kMv1[256]; //killer[ply]
//主搜索着法:强制手优先(staged)+威胁着法+邻域兜底(启发分降序)
//staged 阶段(抄 Rapfi movepick 的 DEFENDFIVE 思想, 2026-10-30):
//  对方有成五点时, 唯一合法的策略集合 = 我方成五点(直接赢) + 挡对方全部成五点。
//  其余任何着法(包括我方冲四反将!)都慢一步——对方下一手直接连五。
//  这一阶段不做宽度截断(可下着法本来就极少), 同时把战术局的分支砍掉一个数量级。
static void genMoves(vector<pair<int,int> >&v,bool rootCall=false){
	v.clear();
	int W=movWidth();
	//2026-12-09: 比较器 —— key 完全相同才比 history(不跨 key, 不改 key 语义, RND 同分判定不受影响)
	auto mvCmp=[](const pair<int,int>&a,const pair<int,int>&b){
		if(a.first!=b.first)return a.first>b.first;
		if(!ordkOn())return a.second>b.second;
		return hMv[a.second]>hMv[b.second];
	};
	//---- 强制阶段: 对方有成五点 ----
	{
		int ow=evFivePointCount(3-pl)>0?winPointCache(3-pl):0; //2026-12-15: O(1) 前置, 无成五点时不扫全盘
		if(ow){
			//2026-11-25: search() 入口已判 winPointCache(pl) 非0 即返回, 所以非根层 mw 必为 0,
			//这里只在根层真查, 省掉每节点一次全盘225格扫描(语义不变)。
			int mw=rootCall?winPointCache(pl):0; //我方成五点: 立即赢, 排最前
			if(mw)v.push_back(make_pair(1<<20,mw));
			//对方全部成五点(活四/双四可能有多个, 全部生成, 搜索自己会证明必败)
			for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
				if(!bd[x][y]&&(x*100+y)!=mw&&evFivePointAt(3-pl,x,y)) //2026-11-25:跳过mw, 原实现在同一点push了两次
					v.push_back(make_pair((x*100+y)==ow?(1<<19):0,x*100+y));
			return; //强制阶段不接受其它着法
		}
	}
	unsigned int sc=newSeenStamp(); //2026-12-16: 递增代次戳替代 625B memset
	addThreatMoves(v,sc,T_O3);
	if((int)v.size()<W){
		vector<pair<int,int> >nb;
		//2026-11-11:开局白第一手贴身。石数==1时(黑刚下天元),原near不分敌我、所有邻点near全同,
		//0分点排序退化成按坐标降序,加上威胁分通道排序改不动,白稳定下(10,9)这种隔2格散点。
		//这里只让"距唯一敌子1格"的8点进候选,下哪个仍由搜索自己挑;不是硬编码着法,也不过滤中盘。
		//PROFILE=base保持旧行为(尺子不动),OPENADJ=0可整体关闭。
		int sx=0,sy=0,stoneCnt=0;
		//2026-12-15: 邻域权重改成"遍历棋子回填周围24格"(供体量: 棋子~20 vs 空点~200), 替代每空点24次邻域检查
		static unsigned char nbW[25][25][3]; //0=near计数 1=nearMy加权 2=nearOp加权
		memset(nbW,0,sizeof nbW);
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(bd[x][y]){
			stoneCnt++;sx=x;sy=y;
			int c=bd[x][y];
			for(int ax=-2;ax<=2;ax++)for(int ay=-2;ay<=2;ay++){
				if(!ax&&!ay)continue;
				int nx=x+ax,ny=y+ay;
				if(nx<1||nx>N||ny<1||ny>N)continue;
				int w=(abs(ax)<=1&&abs(ay)<=1)?4:1;
				nbW[nx][ny][0]++;
				if(c==pl)nbW[nx][ny][1]+=w;else nbW[nx][ny][2]+=w;
			}
		}
		static bool openAdjOn=[](){const char*e=getenv("OPENADJ");return !e||atoi(e)!=0;}();
		bool openAdj=(stoneCnt==1&&openAdjOn&&!baseProfile());
		//2026-10-30: pointVal 已是 O(1) 查缓存, "邻近有子"与否蕴含在类别里
		//2026-11-04:不再按"启发分非0"过滤。候选生成必须独立于评估权重,否则调权重会让候选整体为空。
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			if(bd[x][y]||seenStamp[x][y]==sc)continue;
			//2026-11-06:先算near再算pointVal。原顺序对225个空点全部调用两次跨文件pointVal,
			//其中远离战场的点算完即被丢弃,等于白算;调换后判定结果逐值不变,只省开销
			int near=nbW[x][y][0],nearMy=nbW[x][y][1],nearOp=nbW[x][y][2];
			if(!near)continue; //远离战场的空点不进候选,战场内0分点必须保留
			if(openAdj&&(abs(x-sx)>1||abs(y-sy)>1))continue; //仅开局首手:远点不进候选
			int vb=pointVal(x,y,pl),vo=pointVal(x,y,3-pl);
			//2026-11-11:0分点次级排序拆分己方/敌方邻域,贴己方权重2:1,距离1权重4:1。
			//修的是开局白第一手远离黑子(天元应招稳定下(10,9))的根因:原near只数棋子不分敌我,
			//空棋盘所有邻点near全相同,排序退化成按坐标降序,贴身点被WIDTH=10挤出候选。
			//nk恒为小负值(-200~-104),不会越过真实威胁分;威胁通道(vb-vo非0)完全不受影响。
			//PROFILE=base走旧值(near-100),保证版本3基线逐值等价。
			int nk=baseProfile()?(near-100):(nearMy*2+nearOp-200);
			int key=(vb-vo)?(vb-vo):nk;
			nb.push_back(make_pair(key,x*100+y));
		}
		sort(nb.begin(),nb.end(),mvCmp);
		for(int i=0;i<(int)nb.size()&&(int)v.size()<W;i++)v.push_back(nb[i]);
	}
	sort(v.begin(),v.end(),mvCmp);
	if((int)v.size()>W)v.resize(W); //窄宽度实验:连威胁着法一起截断,测"少而深"是否更强

	}
//静搜着法:只收强制手——己方冲四以上(连杀),对方冲四(必堵)/活三(不挡就被双三)
//不做双威胁全盘扫描:静搜节点量大,每多一次全盘扫描就是几微秒
static void genQ(vector<pair<int,int> >&v){
	v.clear();
	unsigned int sc=newSeenStamp();
	//2026-11-25: 原来这里连续两次 genThreatsCache(各遍历 225 格), 合并为一次遍历。
	//静搜占全部节点的 98%, 每节点省掉一整盘扫描。顺序与去重规则完全不变。
	static vector<pair<int,int> >t,t2; //2026-12-15: 复用缓冲, 免每静搜节点堆分配
	genThreatsPairCache(pl,T_F4,qdeo3()?T_F4:T_O3,t,t2); //QDEO3: 对方只收冲四, 不收活三
	for(int i=0;i<t.size();i++){ //己方冲四/活四:数值0..2,排在最前
		int m=t[i].second;if(seenStamp[m/100][m%100]==sc)continue;
		seenStamp[m/100][m%100]=sc;v.push_back(t[i]);
	}
	for(int i=0;i<t2.size();i++){ //对方冲四(必堵)/活三(必应)
		int m=t2[i].second;if(seenStamp[m/100][m%100]==sc)continue;
		seenStamp[m/100][m%100]=sc;v.push_back(t2[i]);
	}
	sort(v.begin(),v.end());
}
//静态搜索:只搜强制威胁,消"地平线效应"
//ply上限防活三链无限对下(双方轮流活三,树宽且深,靠时间戳兜底会吃掉全部预算)
static bool useTT(); //前向声明(定义在 quiesce 之后)
static bool qttOn(){static bool v=[](){const char*e=getenv("QTT");return !e||atoi(e)!=0;}();return v;} //2026-12-15: 静搜内置换表; 默认开, QTT=0 关
static int quiesce(int alpha,int beta,int ply){
	if(budgetOut()||ply>QMAX||++qNodes>QNODE){qEnsure(ply);return relEval(ply);}
	sNodes++;
	int qtt=0,qAlpha0=alpha;
	int qttBest=0;
	if(qttOn()&&useTT()){
		int bb=0,qh=ttProbe(ttKey,0,alpha,beta,ply,bb);
		if(qh!=TT_NOVAL)return qh; //懒更新: 此处直接返回, 不需要补 evOnPut
		qtt=1;qttBest=bb;
	}
	qEnsure(ply); //2026-12-16: 进入评估读路径前补上本节点落子的 evOnPut
	//2026-11-25: 原来判己方/判对方要各扫一遍全盘(225x2), 合并成一次扫描。
	//静搜占全部搜索节点的 98%, 这是每节点的固定开销。
	int fp=evFivePointBoth(pl,3-pl);
	if(fp&1){if(qtt)ttStore(ttKey,0,WINV-ply,1,0,ply);return WINV-ply;} //我方有成五点:直接赢
	int stand=relEval(ply);
	//"将军"判断:对方有成五点时不能站着不动(否则stand-pat会把必败局面判成还行),
	//必须进入着法搜索去找堵点。这一条丢了,AI会在对手四连面前装看不见。
	bool mustBlock=(fp&2)!=0;
	if(!mustBlock){
		if(stand>=beta){if(qtt)ttStore(ttKey,0,stand,2,0,ply);return stand;}
		if(stand>alpha)alpha=stand;
	}
	vector<pair<int,int> >&v=gQMovePool[ply<300?ply:299];
	genQ(v);
	if(qtt&&qttBest){ //2026-12-15: TT 提示着法在静搜里置顶
		for(int i=0;i<(int)v.size();i++)if(v[i].second==qttBest){
			pair<int,int> tm=v[i];v.erase(v.begin()+i);v.insert(v.begin(),tm);break;
		}
	}
	if(mustBlock&&v.empty()){if(qtt)ttStore(ttKey,0,-(WINV-ply),1,0,ply);return -(WINV-ply);} //连堵点都没有:真被杀
	int qbest=0;
	for(int i=0;i<v.size();i++){
		int m=v[i].second;
		int mx=m/100,my=m%100;
		qMvX[ply+1]=(short)mx;qMvY[ply+1]=(short)my;qEvDone[ply+1]=0;
		qPutLazy(mx,my);
		int val=-quiesce(-beta,-alpha,ply+1);
		if(qEvDone[ply+1])qUndoEv(mx,my);else qUndoNoEv(mx,my);
		if(val>=beta){if(qtt)ttStore(ttKey,0,val,2,m,ply);return val;}
		if(val>alpha){alpha=val;qbest=m;}
	}
	if(qtt)ttStore(ttKey,0,alpha,(alpha>qAlpha0)?1:3,qbest,ply);
	return alpha;
}
//TT 运行时开关:A/B 对照实验用(NOTT=1 关闭),正式对局恒开
static bool useTT(){ static bool v=(getenv("NOTT")==NULL); return v; }
static bool dbgTT(){ static bool v=(getenv("TDBG")!=NULL); return v; }
static int search(int dep,int alpha,int beta,int ply){
	if(budgetOut())return relEval(ply);
	sNodes++;
	if(sdbgOn()){ //盘面一致性校验:搜索里每层应恰好比根多ply颗子
		int st=0;for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(bd[x][y])st++;
		extern int baseStones;
		if(st!=baseStones+ply)fprintf(stderr, "[desync] ply=%d stones=%d expect=%d\n",ply,st,baseStones+ply);
		//哈希一致性:增量维护的 key 必须等于按盘面重算的 key。
		//这一条错了不会崩,只会让 TT 悄悄返回别的局面的分数(最阴险的 bug)
		unsigned long long save=ttKey;
		ttSyncKey();
		if(save!=ttKey)fprintf(stderr, "[hashdesync] ply=%d inc=%llx calc=%llx\n",ply,save,ttKey);
		ttKey=save;
	}
	if(evFivePointCount(pl)>0&&winPointCache(pl))return WINV-ply; //己方一步成五:唯一可直接采信的即时胜(2026-12-15: evFiveCnt 增量计数 O(1) 前置)
	//=== 搜索内防守VCF (2026-10-31) ===
	//为什么需要: 根层只防一手不够。实测根层检测时 10 个候选里已有 8 个是"送杀",
	//说明真正的致命手在 2~3 手之前。而普通搜索 5~10 层看不到 10 步以上的强制序列,
	//对 Rapfi 的棋谱里就表现为"上一手还 +31 万, 下一手直接 -WINV", 中间没有过渡。
	//做法: 靠近根的节点, 若对手已有冲四机会, 就用 VCF 窄搜索问"对手有没有连冲四胜";
	//有则本分支直接判负, 不必再往下搜(这一条对手是必胜的, 搜也是白搜)。
	//三重成本闸: ①只有 ply<=3 ②对手必须先有 T_F4 威胁 ③单次 4000 节点 + 每步总配额。
	if(ply<=3&&dep>=2&&defVcfLeft>0&&!budgetOut()&&evHasThreat(3-pl,T_F4)){
		long long saveCap=vcfNodeCap;
		vcfNodeCap=4000;
		int dummy=0;
		chrono::steady_clock::time_point _vt=chrono::steady_clock::now();
		bool oppWin=vcfWin(3-pl,dummy,0);
		svVcfUs+=chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now()-_vt).count();
		vcfNodeCap=saveCap;
		defVcfLeft--;defVcfUsed++;
		if(oppWin){defVcfHit++;return -WINV+ply;}
	}
	//注意:这里【不再】做"对方有四点=已输"和"深层VCF"判断。
	//两个都实测会在正常局面下误报(引擎以为一边已经赢定),让打分彻底失真;
	//对方成五/活四的威胁由静搜(genQ收对方冲四与活三)和根层VCF处理。
	if(dep<=0){qNodes=0;qEvDone[ply]=1;return quiesce(alpha,beta,ply);} //每叶子独立静搜配额; 上一手已由 sPut 更新过缓存
	//---------------- 置换表探测 ----------------
	//命中且深度足够 -> 直接采信(这就是"同一局面不必重复搜"的收益本体)
	//深度不足 -> 不回填分数,但把它记录的"上次最佳着法"取出来,用来改善排序
	{int rfp=rfpMargin(); //2026-12-15 RFP: 静态分远高于 beta 时浅层直接剪掉(不进着法生成)
	 if(rfp&&dep<=rfpMaxDep()&&ply>0&&beta<WINV-N&&beta>-WINV+N){
		int se=relEval(ply);
		if(se-(long long)rfp*dep>=beta)return se;
	 }}
	int ttMv=0;
	int alpha0=alpha;
	int ttHit=TT_NOVAL;
	if(useTT())ttHit=ttProbe(ttKey,dep,alpha,beta,ply,ttMv);
	if(ttHit!=TT_NOVAL)return ttHit;
	vector<pair<int,int> >v;
	genMoves(v);
	if(gRootPolOn&&ply<=gPolShallowDep&&v.size()>1){
		vector<pair<double,pair<int,int> > >tp;
		for(size_t q=0;q<v.size();q++){
			int mm=v[q].second;
			double k=(double)v[q].first*1e6+gRootPol[(mm/100-1)*N+(mm%100-1)];
			tp.push_back(make_pair(k,v[q]));
		}
		stable_sort(tp.begin(),tp.end(),[](const pair<double,pair<int,int> >&A,const pair<double,pair<int,int> >&B){return A.first>B.first;});
		for(size_t q=0;q<v.size();q++)v[q]=tp[q].second;
	}
	if(v.empty())return relEval(ply); //无候选(棋盘下满/全盘无邻子):按静态分收手,不是判和
	if(ttMv){ //TT 着法置顶:排序收益通常比"多搜一层"还大
		for(int i=0;i<v.size();i++)if(v[i].second==ttMv){
			pair<int,int>tmp=v[i];
			v.erase(v.begin()+i);
			v.insert(v.begin(),tmp);
			break;
		}
	}
	//2026-12-09: killer 着法优先(本 ply 造成过剪枝, 大概率再次剪枝); TT 着法仍保持首位
	if(ordkOn()){
		vector<pair<int,int> >kv;
		for(int kk=0;kk<2;kk++){
			int km=kk?kMv1[ply]:kMv0[ply];
			if(!km||km==ttMv)continue;
			for(int i=0;i<(int)v.size();i++)if(v[i].second==km){kv.push_back(v[i]);v.erase(v.begin()+i);break;}
		}
		if(!kv.empty()){
			size_t at=(ttMv&&!v.empty()&&v[0].second==ttMv)?1:0;
			v.insert(v.begin()+at,kv.begin(),kv.end());
		}
	}
	//2026-12-09: 唯一应手不耗深度(对齐 Rapfi one-reply extension); ply<12 与 dep>=3 双保险防爆
	int ndep=dep-1;
	if(oneExtOn()&&(int)v.size()==1&&dep>=3&&ply<12)ndep=dep;
	int lmpK=lmpMin(),lmpD=lmpDep();
	int fxp=fourXtMaxPly();
	int best=-INF,bestMv=0;
	for(int i=0;i<v.size();i++){
		if(lmpK>0&&dep<=lmpD&&i>=lmpK&&best>-(WINV>>1)){if(!(gPolKeepOn&&gRootPolOn&&ply<=gPolShallowDep&&gRootPol[(v[i].second/100-1)*N+(v[i].second%100-1)]>gPolKeepT))break;} //2026-12-18 LMP: late shallow quiet pruning
		int m=v[i].second;
		sPut(m/100,m%100);
		//PVS(2026-10-28): 首个着法全窗口,其余先零窗口试探。
		//零窗口只回答"是否 > alpha",绝大多数着法直接失败返回,省掉整棵子树的宽窗口开销。
		//fail-soft 下零窗口可能返回真实上界,因此只有 val>alpha 且仍在窗口内才重搜。
		int mdep=ndep;
		if(fxp>0&&dep>=2&&ply<fxp&&evFivePointCount(3-pl)>0)mdep=dep; //2026-12-17 FOURXT: forcing four move keeps depth
		int val;
		if(i==0)val=-search(mdep,-beta,-alpha,ply+1);
		else{
			int rd=0;
			int lm=lmrOn();
			bool ex4=lmrExOn()&&evFivePointCount(3-pl)>0;
			if(lm&&dep>=lmrMinDep()&&i>=3&&!ex4)rd=lm+(i>=6?1:0);
			if(rd>=ndep)rd=ndep>1?ndep-1:0;
			if(rd){val=-search(mdep-rd,-alpha-1,-alpha,ply+1);if(val>alpha)val=-search(mdep,-alpha-1,-alpha,ply+1);}
			else val=-search(mdep,-alpha-1,-alpha,ply+1);
			if(val>alpha&&val<beta)val=-search(mdep,-beta,-alpha,ply+1);
		}
		sUndo(m/100,m%100);
		if(val>best){best=val;bestMv=m;}
		if(sdbgOn()&&ply==1)fprintf(stderr, "  [p1] move(%d,%d) val=%d best=%d\n",m/100,m%100,val,best);
		if(val>alpha){
			alpha=val;
			if(alpha>=beta){
				//2026-12-09: 记录 killer + history(排除 TT 着法, 避免重复计分)
				if(ordkOn()&&m!=ttMv){
					if(kMv0[ply]!=m){kMv1[ply]=kMv0[ply];kMv0[ply]=m;}
					hMv[m]+=dep*dep;
					if(hMv[m]>(1<<20))for(int q=0;q<2526;q++)hMv[q]>>=1;
				}
				break; //剪枝
			}
		}
	}
	//---------------- 置换表写入 ----------------
	//超时不写:预算耗尽的节点返回的是静态分兜底值,存进去会把垃圾分数当真值污染后续搜索
	if(!budgetOut()){
		//best<=alpha0:所有着法都没能抬高 alpha,这是"真实值不超过 best" -> 上界
		//best>=beta :因剪枝提前退出,这是"真实值不低于 best" -> 下界
		int flag=best<=alpha0?3:(best>=beta?2:1);
		if(useTT())ttStore(ttKey,dep,best,flag,bestMv,ply);
	}
	return best;
}
//兜底着法:任何情况下都不能返回0(0会被上层当成"AI无着法"直接判负)
//只在根层搜索因预算耗尽一无所获时使用,近似贪心一步
static int anyMove(){
	int bestV=-(1<<30),bestM=0,x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	if(x0>x1||y0>y1){x0=1;x1=N;y0=1;y1=N;} //2026-11-04:空盘包围盒无效,回退全盘保证返回合法点
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y])continue;
		int v=pointVal(x,y,pl)+pointVal(x,y,3-pl)*9/10;
		v-=(abs(x-(N+1)/2)+abs(y-(N+1)/2))*2;
		if(v>bestV){bestV=v;bestM=x*100+y;}
	}
	return bestM;
}
//2026-12-18: 对外暴露的兜底着法(保证任何时候都有合法落点可返回)
int fallbackMove(){return anyMove();}
//2026-11-01: VCT 统计(供 bench 汇总, 判断 VCT 是否真被跑到/真找到杀)
long long gVctCalls=0,gVctHits=0,gVctUs=0;
//2026-11-09:全盘极严近优随机化,打破"每局都走同一条固定套路"。
//搜索本身一点不动(只记录),故score/nodes/depth与RND=0逐值一致,只有最终着法可能变。
//池子双条件:①根层候选静态排序分与最优着法完全相同(|key-bestKey|<=RNDEPS,默认0)
//②零窗口值不低于该层alpha(没暴露明显劣势)。两者都极严,全盘生效,不分开局/中盘。
//不用搜索分建池:PVS零窗口返回窗口边界值不是真分(实测50局11:39),而真分<=alpha的着法
//在现有窗口下根本拿不到精确值;额外重搜又吃时间(v5实测nodes+894%会掉深度)。
//超时层候选不足时回退到最后一个完整层(仍要求bestMv在该层记录里)。
//RND=0关闭(严格等价验证用);RNDSEED固定种子;RNDEPS默认0;RNDTOP默认3;RNDDBG打印池子。
//必胜/必败分区不随机,池子不足2个也不随机。
static bool rndOn(){static bool v=(getenv("RND")==NULL||atoi(getenv("RND"))!=0);return v;}
static int rndEps(){static int v=[]()->int{const char*e=getenv("RNDEPS");int d=e?atoi(e):0;return d<0?0:d;}();return v;}
static int rndTop(){static int v=[]()->int{const char*e=getenv("RNDTOP");int k=e?atoi(e):3;return k<2?2:k;}();return v;}
static int rndDbg(){static int v=(getenv("RNDDBG")!=NULL);return v;}
//2026-11-11 fix: opening symmetric replies all share one static key.
static bool rndEqAll(){static bool v=(getenv("RNDEQALL")==NULL||atoi(getenv("RNDEQALL"))!=0);return v;}
//2026-11-11 fix2: pointVal ignores distance, so a point 2 steps away can share
//the very same static key(10800) with a touching reply. Opening random pool then
//rolled far-away junk moves. Keep only candidates no farther than bestMv in the
//opening; search/movegen/eval are untouched. RNDDIST=0 restores old behaviour.
static bool rndDistOn(){static bool v=(getenv("RNDDIST")==NULL||atoi(getenv("RNDDIST"))!=0);return v;}
static int nearStoneDist(int m){
	int x=m/100,y=m%100;
	for(int d=1;d<=3;d++)for(int ax=-d;ax<=d;ax++)for(int ay=-d;ay<=d;ay++){
		if(max(abs(ax),abs(ay))!=d)continue;
		int nx=x+ax,ny=y+ay;
		if(nx<1||nx>N||ny<1||ny>N)continue;
		if(bd[nx][ny])return d;
	}
	return 4;
}
//2026-11-11:三档触发。前 OPENFIRST 手(默认6,即双方各3手)100%随机——用户要求开局绝不固定;
//第7~RNDOPEN手用 RNDOPENPROB(默认50),中后期 RNDPROB(默认12)。
//v11旧池子实测恒为1,等于全程没随机,所以旧版"开局50%/中盘12%"的棋力结论全部作废。
static int rndProb(){static int v=[]()->int{const char*e=getenv("RNDPROB");int d=e?atoi(e):12;if(d<0)d=0;if(d>100)d=100;return d;}();return v;}
static int rndOpen(){static int v=[]()->int{const char*e=getenv("RNDOPEN");int k=e?atoi(e):8;return k<0?0:k;}();return v;}
static int rndOpenProb(){static int v=[]()->int{const char*e=getenv("RNDOPENPROB");int k=e?atoi(e):50;if(k<0)k=0;if(k>100)k=100;return k;}();return v;}
static int rndOpenFirst(){static int v=[]()->int{const char*e=getenv("OPENFIRST");int k=e?atoi(e):6;return k<0?0:k;}();return v;}
static int rndOpenFirstProb(){static int v=[]()->int{const char*e=getenv("OPENFIRSTPROB");int k=e?atoi(e):100;if(k<0)k=0;if(k>100)k=100;return k;}();return v;}
static mt19937&rndGen(); //前置声明:rndGen定义在本块之后
//2026-11-18:随机选点改为"按评分差"决定概率(RNDMODE=legacy 可切回旧按手数分档)。
//温度T=概率衰减尺度: 候选比最优差 T 分时, 被选中的概率降到最优的 1/e。
//默认取当前活三权重(gW[6])的 1/3, 即"差三分之一个活三"已经是明显差距。
//2026-11-18:根层全窗口开关。默认根层是 PVS: 首着全窗口, 其后零窗口试探,
//只有能抬高 alpha 的着法才重搜 -> 次优候选只拿到"<=alpha"的界, 拿不到精确分,
//随机选点就只能靠浅层重搜(2层)去补, 那等于用浅评估覆盖深搜。
//ROOTFULL=1: 根层每个候选都跑全窗口, 互不污染, 每个点拿到同深度的精确分。
//代价是失去根层剪枝(深度会掉), 需实测。
//2026-11-18:宽容窗口的容忍度 tol。根层试探时用窗口 (alpha-tol, alpha+1):
//真实值落在窗口内 -> 直接得到精确分; 高于 alpha -> fail-high 再全窗口重搜;
//不高于 alpha-tol -> fail-low, 判定"比最优差得太多", 概率归零且不再花时间。
//tol=3T 对应 softmax 概率约 5%(exp(-3)), 比这更远的差已经没有任何随机价值。
static int rndTemp(); //前置声明: rndTol 默认值取 3*温度, 定义在其后
static int rndTol(){
	static int v=[]()->int{
		const char*e=getenv("RNDTOL");
		if(e){int k=atoi(e);return k<0?0:k;}
		return rndTemp()*3;
	}();
	return v;
}
static bool rootFull(){
	static int v=[]()->int{const char*e=getenv("ROOTFULL");return e?atoi(e):0;}();
	return v!=0;
}
static int rndTemp(){
	static int v=[]()->int{
		const char*e=getenv("RNDT");
		if(e){int k=atoi(e);return k<1?1:k;}
		int w=gW[6]>0?gW[6]:1677;
		int t=w/3;
		return t<100?100:t;
	}();
	return v;
}
static bool rndRoll(int stones){
	int p;
	if(stones<rndOpenFirst())p=rndOpenFirstProb();
	else if(stones<=rndOpen())p=rndOpenProb();
	else p=rndProb();
	if(p<=0)return false;
	if(p>=100)return true;
	uniform_int_distribution<int>d(0,99);
	return d(rndGen())<p;
}
//2026-11-18:种子加固。旧实现只用 steady_clock 单个整数播种;
//Botzone 每回合重启进程, 容器内 CLOCK_MONOTONIC 从容器创建算起、启动耗时稳定,
//种子可能完全相同 -> 整局开局退化成固定(实测种子差1就能打散, 唯"完全相同"才会锁死)。
//改为 random_device(Linux /dev/urandom) + 时钟 + clock() + pid 多源 seed_seq 混合。
//显式 RNDSEED 时行为与旧版逐值一致, 自对弈脚本的复现性不受影响。
static unsigned rndPid(){
#ifdef _WIN32
	return (unsigned)_getpid();
#else
	return (unsigned)getpid();
#endif
}
static mt19937 rndMake(){
	mt19937 gen;
	const char*e=getenv("RNDSEED");
	if(e){gen.seed((unsigned)atoi(e));return gen;}
	unsigned long long t=(unsigned long long)chrono::steady_clock::now().time_since_epoch().count();
	unsigned long long c=(unsigned long long)clock();
	unsigned p=rndPid();
	unsigned r0=(unsigned)t,r1=(unsigned)(t>>17);
	try{std::random_device rd;r0=rd();r1=rd();}catch(...){}
	seed_seq sq{(unsigned)t,(unsigned)(t>>32),(unsigned)c,p,r0,r1,(unsigned)((t>>7)*2654435761u)};
	gen.seed(sq);
	gen.discard(8);
	return gen;
}
static mt19937&rndGen(){
	static mt19937 g=rndMake();
	return g;
}

int searchBest(int maxDep,long long maxNodes,int timeMs,int&score){
	int rootLast=gLastMove;
	gRootPolOn=false;
	sNodes=0;qNodes=0;nodeLimit=maxNodes;lastDepth=0;budgetTimeUp=false;budgetLayerUp=false;
	//2026-12-09: 默认【跨手复用】——只老化不清表, 让上一手的搜索结论留给下一手(强引擎通行做法,
	//对标 Rapfi 的 incGeneration)。原注释担心的"上一局残留中毒"由代数(gen)隔离, 不需要整表清空。
	//实测(同局连续局面严格配对): 800ms 深度 8.38->8.88(+0.50)、节点 -6.5%、命中率 +2.5pp;
	//300ms 深度 +0.67; 100ms 仅 +0.04(低预算档省下的时间不够换一层)。TTKEEP=0 可退回逐条清空。
	if(useTT()){
		const char*tk=getenv("TTKEEP");
		if(!tk||atoi(tk)!=0)ttAge(); else ttClear();
	}
	syncBBox(); //外层可能直接改过bd(库生成器/反库),先校正包围框再搜
	{int st=0;for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(bd[x][y])st++;baseStones=st;}
	//2026-11-11:空盘首手随机。genMoves 因 near=0 返回空,旧逻辑直接 anyMove()(固定天元),
	//连随机化块都进不去,所以每局第一手完全相同。这里只从中心3x3等强点随机挑一个,
	//不搜索不吃时间(空盘本来也不搜);RND=0 / PROFILE=base 保持原行为。
	if(baseStones==0&&rndOn()&&!baseProfile()){
		static int c9[9]={707,708,709,807,808,809,907,908,909};
		uniform_int_distribution<int>dis(0,8);
		score=0;return c9[dis(rndGen())];
	}
	int totalTime=timeMs;
	if(totalTime<150)totalTime=150; //引擎自保:预算<150ms连dep=2都跑不完,会退化成一步贪心兜底
	timeLimit=totalTime;
	vcfAbortHook=budgetOut; //深层VCF受主搜索总预算约束,不许单飞
	t0=chrono::steady_clock::now();
	{ //开关: SVDEF=0 关掉搜索内检测(用于A/B测它的真实收益与代价)
		const char*e=getenv("SVDEF");
		bool on=(e!=NULL)&&atoi(e)!=0; //默认关闭: 实测开启后主搜索深度从5/10/7掉到3(原因未定位), 需SVDEF=1显式开启
		defVcfLeft=on?((totalTime>=700)?300:120):0;
	}
	defVcfUsed=0;defVcfHit=0;svVcfUs=0;
	evRebuild(); //增量评估缓存全量重建(每步一次, 之后 sPut/sUndo 增量维护)
	//2026-12-10: NNUE 开关. 载入权重(幂等)并按当前棋盘全量重建累加器;
	//之后每手由 evOnPut/evOnUndo 增量维护, evalStm 直接读累加器(约 6.7us/次落撤)
	//2026-12-13: policy 排序与 value 评估解耦 —— NNUEPOL 只需要权重, 不需要累加器
	//(policy 只在根层算一次, 40us; 累加器是每节点 6.7us 的大开销, 只有 NNUE=1 才维护)
	const char*polEnv=getenv("NNUEPOL");
	bool polNeed=(polEnv&&atoi(polEnv)!=0);
	if(nnueOn()||polNeed){
		if(!nnueReady()){
			const char*wn=getenv("NNUEFILE");
			if(!nnueLoad(wn?wn:"weights.bin"))fprintf(stderr,"[NNUE] 权重载入失败: %s\n",wn?wn:"weights.bin");
		}
		if(nnueOn()&&nnueReady())nnueReset(pl);   //累加器只为 value 评估服务
	}
	//根层绝杀检测:只用VCF(连续冲四)。VCF算法封闭——每手都是必被堵的冲四,
	//对手没有分支,假报几乎不可能;VCT(连续活三)防守分支多,早期版本(10-28前)实测假报率高。
	//2026-11-25 更正: 那个假报的根因是 vct 改盘面未同步评估缓存, 已于 11-01 修复(进攻侧实测
	//95次调用命中49次无翻车);现在 vDefOk 在预算耗尽/到深度顶时一律按"能挡住"返回, 错误方向
	//已经变成【漏报】而不是误报。上面这句旧注释曾误导过判断, 保留修正版以免再次踩坑。
	//暂不用于"即时判胜",只在工具/测试里做分析(见tools/verify.cpp)
	//mv必须非0才采信:杀棋函数返回真但没回填着法时退回正常搜索
	//注: vcf/vct 直接改 bd 但"放-收"严格配对且不读评估缓存, 缓存依然有效
	int mv;
	if(vcfWin(pl,mv,min(timeMs/8,150))&&mv&&legal(mv/100,mv%100)){score=WINV;return mv;}
	//VCT 探针: 防守侧全邻域枚举, 结论只由"防守方找不到任何一手"得出。
	//2026-12-09: 改回【默认开】。2026-12-02 曾因「50 局 24:25 中性」改成默认关, 那个推理是错的:
	//自对弈双方同引擎同 VCT, 威胁信息完全对称, 中性是结构性必然, 证明不了 VCT 无用。
	//强引擎的威胁搜索(VCF/VCT)没有不开的; 价值在【对手造威胁时提前看见杀】, 自对弈里没人给你这个便宜。
	//成本 min(timeMs/6,45) = 800ms 时 5.6%, 且只在己方已有活三以上威胁时才跑。USEVCT=0 关闭做 A/B。
	const char*vctEnv=getenv("USEVCT");
	if(!vctEnv||atoi(vctEnv)!=0){
		vector<pair<int,int> >th0;genThreatsCache(pl,T_O3,th0);
		if(!th0.empty()){
			int vm2=0;chrono::steady_clock::time_point v0=chrono::steady_clock::now();
			bool vok=vctWin(pl,min(timeMs/6,45),vm2);
			gVctUs+=chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now()-v0).count();
			gVctCalls++;
			if(getenv("VCTDBG"))fprintf(stderr,"[vct] nodes=%lld hit=%d mv=%d\n",vctNodes,(int)(vok&&vm2),vm2);
			if(vok&&vm2&&legal(vm2/100,vm2%100)){gVctHits++;score=WINV;return vm2;}
		}
	}
	//哈希与盘面对齐:VCF 探测可能动过 bd,因此放在它之后。整盘重算只在根做一次(225次异或,可忽略)
	ttSyncKey();
	//=== 根层防守VCF (2026-10-31) ===
	//诊断依据: 对 Rapfi 的棋谱里, 崩盘前一手引擎还评估自己 +30 万, 下一手直接 -WINV(必败),
	//中间没有任何过渡。这只能是"送杀": 走出一手让对手的连续冲四(VCF)成立, 而主搜索深度
	//5~8 层看不到 6 步以上的强制序列。这也解释了为什么调权重无效——问题不在评估精度。
	//做法: 根层把每个候选着法落下去, 问"对手现在有没有 VCF"; 有 = 这手是送杀, 排到最后。
	//成本可控的原因: ①先做廉价前置(对手有冲四机会才可能VCF); ②VCF每步只有1个堵点,
	//分支因子≈1, 单次检测 10~18ms 已能搜很深。
	set<int> suicide;
	{ //开关: DEFVCF=0 关闭根层防守VCF(实测无收益却吃掉 20~40% 时间预算, 用于A/B)
		const char*e=getenv("DEFVCF");
		if(e&&atoi(e)==0)goto defvcfDone;
	}
	if(totalTime>=250){
		vector<pair<int,int> > v0;
		genMoves(v0,true);
		int K = totalTime>=700?24:10;
		int perMs = totalTime>=700?18:10;
		int detN=0;
		for(int i=0;i<(int)v0.size()&&i<K;i++){
			if(timeUp())break; //总预算见底就收手, 保证还能正常搜
			int m=v0[i].second;
			sPut(m/100,m%100);
			bool danger=0;
			{
				vector<pair<int,int> > th;
				genThreatsCache(pl,T_F4,th); //此时 pl 已翻转为对手
				if(!th.empty()){
					int dummy=0;
					danger=vcfWin(pl,dummy,perMs);
				}
			}
			sUndo(m/100,m%100);
			if(danger)suicide.insert(m);
			detN++;
		}
		if(getenv("DETDBG"))fprintf(stderr,"[defvcf] checked=%d suicide=%d\n",detN,(int)suicide.size());
	}
	defvcfDone:;
	//=== 根层防守 VCT (2026-11-01) ===
	//进攻 VCT 实测只在占优时命中(tb25 档 27 次调用命中 10 次; tb35 档 283 次 0 命中),
	//因为劣势局面本来没有杀可找。对症我们输棋模式的是防守侧: 逐个试走候选,
	//看对手是否已有 VCT 强杀(连续活三/冲四), 有则这手等于送杀, 排到候选末尾。
	if(getenv("DEFVCT")){
		vector<pair<int,int> > vv;
		genMoves(vv,true);
		int K=totalTime>=700?6:4;
		int perMs=totalTime>=700?20:10;
		int n=0;
		for(int i=0;i<(int)vv.size()&&i<K;i++){
			if(timeUp())break;
			int m=vv[i].second;
			sPut(m/100,m%100);
			bool danger=0;
			{
				vector<pair<int,int> > th;
				genThreatsCache(pl,T_O3,th); //pl 已被 sPut 翻转为对手
				if(!th.empty()){int vm=0;danger=vctWin(pl,perMs,vm);}
			}
			sUndo(m/100,m%100);
			if(danger)suicide.insert(m);
			n++;
		}
		if(getenv("DETDBG"))fprintf(stderr,"[defvct] checked=%d suicide=%d\n",n,(int)suicide.size());
	}

	//2026-12-09: 每手清空 killer/history(跨手局面结构不同, 复用无益)
	if(ordkOn()){memset(kMv0,0,sizeof kMv0);memset(kMv1,0,sizeof kMv1);memset(hMv,0,sizeof hMv);}
	int bestMv=0,bestV=-INF;
	vector<pair<int,int> >lastVals; //最后一次迭代层每个根候选的(val,m)
	vector<int>lastKeys;            //对应的静态排序分key
	vector<int>lastExact;            //1=该候选拿到了与主搜索同深度的精确分(2026-11-18)
	int lastAlpha=-INF;
	vector<pair<int,int> >fullVals; //最后一个完整层的记录(超时层候选不足时回退)
	vector<int>fullKeys;
	vector<int>fullExact;            //同上, 完整层版本
	int fullAlpha=-INF;
	int lastDep=0;                  //最后一次迭代层的深度(真实分复核按此深度重搜)
	int fullDep=0;                  //最后一个完整层的深度
	//2026-11-25: 根局面在整个迭代加深期间不变(sPut/sUndo 严格配对, pl 不减),
	//候选只算一次。原来每层都重跑 genMoves(225x25 邻域 + 2 次全盘威胁扫描),
	//6~10 层就白烧 5~9 遍。循环内对 v 的重排/置顶仍作用在副本上, 语义完全不变。
	vector<pair<int,int> >baseMoves;
	genMoves(baseMoves,true);
	//2026-12-13: 用 NNUE policy 头给根层候选重排(NNUEPOL=1 完全按 policy; =2 只做同分组内二级键)
	//动机: 评估头泛化差, 但 policy 只影响"先搜哪个", 错了也只是慢一点, 不会把方向带偏
	static int polMode=[](){const char*e=getenv("NNUEPOL");return e?atoi(e):0;}();
	static int rawPolMode=[](){const char*e=getenv("RAWPOL");return e?atoi(e):2;}();
	if(rawPolMode)polMode=rawPolMode;
	if(polMode&&(nnueReady()||rawPolMode)){
		static float pv225[225];
		bool polOk=rawPolMode?rawPolicyRoot(pl,pv225,rootLast):(nnueReady()&&nnuePolicyRoot(pl,pv225));
		if(polOk){
			vector<pair<double,pair<int,int> > > tmp;
			for(int i=0;i<(int)baseMoves.size();i++){
				int m=baseMoves[i].second;
				double sc=pv225[(m/100-1)*N+(m%100-1)];
				double k=(polMode==1)?sc:((double)baseMoves[i].first*1e6+sc);
				tmp.push_back(make_pair(k,baseMoves[i]));
			}
			stable_sort(tmp.begin(),tmp.end(),[](const pair<double,pair<int,int> >&A,const pair<double,pair<int,int> >&B){return A.first>B.first;});
			for(int i=0;i<(int)tmp.size();i++)baseMoves[i]=tmp[i].second;
			if(rawPolMode&&gPolShallowDep>0){memcpy(gRootPol,pv225,sizeof(pv225));gRootPolOn=true;}
		}
	}
	for(int dep=minStartDep();dep<=maxDep;dep++){
		vector<pair<int,int> >v=baseMoves;
		if(v.empty()){score=0;return anyMove();} //2026-11-04:不再返回可能已被占用的固定天元
		if(!suicide.empty()){ //送杀着法排到最后(不删: 万一全都送杀, 还得挑一个死得最慢的)
			vector<pair<int,int> > keep,ban;
			for(int i=0;i<(int)v.size();i++){
				if(suicide.count(v[i].second))ban.push_back(v[i]);
				else keep.push_back(v[i]);
			}
			keep.insert(keep.end(),ban.begin(),ban.end());
			v=keep;
		}
		if(!rootBan.empty()){ //反库降权:保留着法,只排到最后
			vector<pair<int,int> >keep,ban;
			for(int i=0;i<v.size();i++){
				bool b=0;
				for(int j=0;j<rootBan.size();j++)if(rootBan[j]==v[i].second){b=1;break;}
				if(b)ban.push_back(v[i]); else keep.push_back(v[i]);
			}
			keep.insert(keep.end(),ban.begin(),ban.end());
			v=keep;
		}
		//2026-12-17 rootsort: 默认开启(ROOTSORT=0 关闭)。用上一层根候选值降序稳定重排根着法,
		//让更优候选先搜、alpha 更早抬高, 后面的候选宽容窗直接 fail-low 省时间; 只改根层顺序不改结果定义。
		if(dep>2&&!lastVals.empty()){static bool rs=[](){const char*e=getenv("ROOTSORT");return !e||atoi(e)!=0;}();if(rs){
			int n=(int)v.size();vector<int>valOf(n,-INF);
			for(int q=0;q<n;q++){int m=v[q].second;for(size_t j=0;j<lastVals.size();j++)if(lastVals[j].second==m){valOf[q]=lastVals[j].first;break;}}
			vector<int>idx(n);for(int q=0;q<n;q++)idx[q]=q;
			stable_sort(idx.begin(),idx.end(),[&](int a,int b){return valOf[a]>valOf[b];});
			vector<pair<int,int> >nv2(n);for(int q=0;q<n;q++)nv2[q]=v[idx[q]];
			v.swap(nv2);
		}}
		if(bestMv){ //上次最佳置顶,提升排序
			for(int i=0;i<v.size();i++)if(v[i].second==bestMv){
				pair<int,int> tmp=v[i];
				v.erase(v.begin()+i);
				v.insert(v.begin(),tmp);
				break;
			}
		}
		//TT 记录着法优先(来自更深一轮的搜索结果,比浅层的 bestMv 更可信)
		{int ttmv=0;
		 if(useTT())ttProbe(ttKey,dep,-INF,INF,0,ttmv); //根层窗口与内部不同,这里只取着法,不采信分数
		 if(ttmv&&ttmv!=bestMv)for(int i=0;i<v.size();i++)if(v[i].second==ttmv){
			pair<int,int> tmp=v[i];
			v.erase(v.begin()+i);
			v.insert(v.begin(),tmp);
			break;
		 }}
		//分层预算:从【剩余时间】里分,深层多分(价值高),总时间硬顶
		long long elapsed=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t0).count();
		long long rem=totalTime-elapsed;
		if(rem<30)break;                        //剩余不够起一层,停(门槛不能高:曾设100ms导致50ms预算一步不搜)
		//层预算:本层最多吃掉剩余时间的60%,留40%给更深层。
		//曾用 rem*2/layersLeft 平分,300ms要摊成8层->首层只有75ms,
		//分支多的局面连dep=2都搜不完(bestV停在-INF),却仍把半成品着法当结果用。
		//2026-12-09: 层预算占比改成可调(LAYERF, 默认 60 = 原 3/5), 用于量化"预算利用率"上限
		static const int LAYERF=[]()->int{const char*e=getenv("LAYERF");if(!e)return 60;int k=atoi(e);if(k<20)k=20;if(k>100)k=100;return k;}();
		layerLimit=max(80,(int)(rem*LAYERF/100));
		lt0=chrono::steady_clock::now();        //层计时重置
		budgetLayerUp=false;
		//2026-12-09: 渴望窗 —— 以上一个完整层的分数为心开窄窗; fail 则全窗重搜, 正确性不变
		//2026-12-09 fix: 只收 beta 侧(alpha 恒 -INF), 避免 fail-low 时 bestV 被钉在窗下界污染下一轮
		int aHi=INF;
		if(aspirOn()&&fullDep>0&&fullAlpha<WINV-N&&fullAlpha>-(WINV-N)){
			int aw=abs(fullAlpha)/4;if(aw<3000)aw=3000;
			aHi=fullAlpha+aw;
		}
		int alpha=-INF,curBest=0;
		bool complete=1;
		vector<pair<int,int> >vals; //(val,m):近优池用
		vector<int>keys;            //对应的key
		vector<int>exs;             //1=该候选拿到同深度精确分, 0=只知"比最优差超过tol"
		int tol=rndTol();
		for(int i=0;i<v.size();i++){
			if((layerUp()||timeUp())&&curBest){complete=0;break;} //层超时:未完成
			int m=v[i].second;
			sPut(m/100,m%100);
			int val,ex=1;
			if(rootFull()){
				val=-search(dep-1,-INF,INF,1); //全窗口: 每个候选拿到精确分
			}else if(!curBest||alpha<=-INF+4096){ //首着: 全窗口(有渴望窗时先试窄 beta, fail 再全窗)
				if(aHi<INF){val=-search(dep-1,-aHi,-alpha,1);if(val>=aHi)val=-search(dep-1,-INF,-alpha,1);}
				else val=-search(dep-1,-INF,-alpha,1);
			}
			else if(!rndOn()){ //RND=0: 保持原零窗口PVS, 保证关随机时与旧版逐值等价
				val=-search(dep-1,-alpha-1,-alpha,1);
				if(val>alpha)val=-search(dep-1,-INF,-alpha,1);
			}
			else{
				//2026-11-18: 宽容窗口替代零窗口。窗口 (alpha-tol, alpha+1):
				//差得不多 -> 直接得到精确分(可直接参与概率分配);
				//反而更好 -> fail-high, 再全窗口重搜一次拿精确分;
				//差超过 tol -> fail-low, 概率归零, 与零窗口一样便宜。
				val=-search(dep-1,-alpha-1,-alpha+tol,1);
				if(val>alpha){val=-search(dep-1,-INF,INF,1);ex=1;}
				else ex=(val>alpha-tol)?1:0;
			}
			sUndo(m/100,m%100);
			if(rndOn()){vals.push_back(make_pair(val,m));keys.push_back(v[i].first);exs.push_back(ex);}
			if(val>alpha||!curBest){alpha=val;curBest=m;}
		}
		if(!curBest)break; //连第一个着法都没搜完,停止加深
		//着法总是采纳(best effort:排序后的前几个着法是认真的);
		//分数只有完整搜完的层才采纳(超时截断分是垃圾)
		bestMv=curBest;
		lastVals=vals;lastKeys=keys;lastAlpha=alpha;lastDep=dep;lastExact=exs; //超时层也保存:池里都是真搜过的着法
		if(complete){bestV=alpha;lastDepth=dep;fullVals=vals;fullKeys=keys;fullAlpha=alpha;fullDep=dep;fullExact=exs;}
		if(sdbgOn()){ //每层诊断: 用时/节点/是否完成
			long long el=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t0).count();
			fprintf(stderr,"[sdbg] dep=%d el=%lldms nodes=%lld cand=%d complete=%d val=%d\n",dep,el,sNodes,(int)v.size(),(int)complete,alpha);
		}
		if(bestV>=WINV-N)break; //已必胜,停止加深
		if(!complete||timeUp())break;
	}
	score=bestV;
	if(!bestMv||bestMv<100||!legal(bestMv/100,bestMv%100)){bestMv=anyMove();score=0;} //兜底:预算被杀棋探测吃光时也不能返回"无着法"
	//2026-11-11重写:v11旧池子要求「静态分完全相同 + 零窗口>=alpha」,RNDDBG实测
	//开局1/2/3子、中盘6/10/14子 pool 恒为1或0(换5个种子落点全不变)——等于全程没随机。
	//改为两级池:①严格等价池(旧条件)②不足2个时用「最后完整层静态分前RNDTOP名」补齐,
	//并把bestMv强制放进池,保证原最优点始终有机会被选中。搜索本身一点不动,不吃时间。
	if(rndOn()&&bestMv&&!baseProfile()){
		vector<pair<int,int> >pv=lastVals;vector<int>pk=lastKeys;int pa=lastAlpha;
		if(fullVals.size()>1){pv=fullVals;pk=fullKeys;pa=fullAlpha;} //完整层候选齐全(实测10个)
		int bestIdx=-1,bestKey=0;
		for(int i=0;i<(int)pv.size();i++)if(pv[i].second==bestMv){bestIdx=i;bestKey=pk[i];break;}
		if(bestIdx<0){for(int i=0;i<(int)pk.size();i++)if(pk[i]>bestKey)bestKey=pk[i];}
		//2026-11-19: 必败局面彻底关随机。败局里所有候选的分差=被杀步数之差(常<tol),
		//softmax 会把它们当近似平局开抽(线上 v13 第22手 10 个候选差 2 分就开抽了)。
		//败局分=-(WINV-ply) 天然带"撑几步"信息, alpha-beta 的 bestMv 即最顽强抵抗步:
		//对面算杀没算透时, 最顽强的防守才可能捡漏, 抽签只会更快送掉。
		bool lostRoot=(pa<=-(WINV-N));
		vector<int>pool;
		//2026-11-18 v2: 拿到"与主搜索同深度精确分、且与最优差不超过 tol"的候选, 直接优先入池。
		//这些分数来自根层宽容窗口的精确重算(见 dep 循环内), 不是另跑的浅层搜索。
		{vector<int> xe=(fullVals.size()>1)?fullExact:lastExact;
		 if(!lostRoot&&xe.size()==pv.size())
			for(size_t i=0;i<pv.size();i++)
				if(xe[i]&&pv[i].first>pa-rndTol()){
					bool dup=0;for(size_t j=0;j<pool.size();j++)if(pool[j]==pv[i].second){dup=1;break;}
					if(!dup)pool.push_back(pv[i].second);
				}
		}
		//精确候选只要存在就完全接管: 旧的两级池(静态同分+RNDTOP补齐)只在拿不到任何精确分时兜底,
		//否则会把没有精确分的点补进来, 末尾 softmax 又要滤掉, 纯属浪费还可能重复。
		bool oldPoolMode=0;
		if(!lostRoot&&pool.empty()&&pa<WINV-N&&pa>-(WINV-N)){oldPoolMode=1;
			//①严格等价池:静态分完全相同且零窗口没暴露劣势
			for(int i=0;i<(int)pv.size()&&(int)pool.size()<rndTop();i++){
				if(abs(pk[i]-bestKey)>rndEps())continue;
				if(pv[i].first<pa)continue;
				pool.push_back(pv[i].second);
			}
			//②排名补齐:静态排序分前RNDTOP名(越靠前越接近最优),去重
			if((int)pool.size()<2){
				vector<int>ord;for(int i=0;i<(int)pv.size();i++)ord.push_back(i);
				sort(ord.begin(),ord.end(),[&](int a,int c){return pk[a]>pk[c];});
				for(int k2=0;k2<(int)ord.size()&&(int)pool.size()<rndTop();k2++){
					int m=pv[ord[k2]].second;
					bool dup=0;for(int j=0;j<(int)pool.size();j++)if(pool[j]==m){dup=1;break;}
					if(!dup)pool.push_back(m);
				}
			}
			//bestMv可能来自超时层、不在完整层记录里,必须留在池中
			{bool has=0;for(int j=0;j<(int)pool.size();j++)if(pool[j]==bestMv){has=1;break;}
			 if(!has)pool.push_back(bestMv);}
			//2026-11-11 fix: old pool capped at RNDTOP(3); coord-desc tiebreak kept
			//only the 3 largest-coord replies. In the opening add EVERY candidate
			//sharing bestKey, so all 8 symmetric directions can be rolled.
			if(baseStones<rndOpenFirst()&&rndEqAll()){
				for(int i=0;i<(int)pv.size();i++){
					if(abs(pk[i]-bestKey)>rndEps())continue;
					int m=pv[i].second;
					bool dup=0;for(int j=0;j<(int)pool.size();j++)if(pool[j]==m){dup=1;break;}
					if(!dup)pool.push_back(m);
				}
			}
		}
		//2026-11-11 fix2: drop far-away points from the opening pool.
		if(oldPoolMode&&baseStones<rndOpenFirst()&&rndDistOn()&&pool.size()>1){
			int d0=nearStoneDist(bestMv);
			vector<int>np;
			for(int i=0;i<(int)pool.size();i++)if(nearStoneDist(pool[i])<=d0)np.push_back(pool[i]);
			pool=np; //size<=1 => no roll, fall back to the searched best move
		}
		if(rndDbg()){ //候选分分布: val=根层搜索分, key=静态排序分
			int bv=-(1<<30);
			for(int i=0;i<(int)pv.size();i++)if(pv[i].first>bv)bv=pv[i].first;
			for(int i=0;i<(int)pv.size();i++)
				fprintf(stderr,"[cand] %d,%d val=%d d=%d key=%d\r\n",
					pv[i].second/100,pv[i].second%100,pv[i].first,bv-pv[i].first,pk[i]);
		}
		if(getenv("RNDSCORE")){ //诊断: 池内候选在各深度下的全窗口精确分(不影响主搜索)
			for(size_t si=0;si<pool.size();si++){
				int mm=pool[si];
				for(int dd=2;dd<=4;dd+=2){
					sPut(mm/100,mm%100);
					int vv=-search(dd-1,-INF,INF,1);
					sUndo(mm/100,mm%100);
					fprintf(stderr,"[sc] %d,%d dep=%d v=%d\r\n",mm/100,mm%100,dd,vv);
				}
			}
		}
		if(rndDbg())fprintf(stderr,"[rnd] stones=%d alpha=%d lost=%d eps=%d recs=%d full=%d bestKey=%d pool=%d best=%d,%d\n",
			baseStones,pa,(int)lostRoot,rndEps(),(int)pv.size(),(int)fullVals.size(),bestKey,(int)pool.size(),
			bestMv/100,bestMv%100);
		bool legacyRnd=(getenv("RNDMODE")&&string(getenv("RNDMODE"))=="legacy");
		if(pool.size()>1&&legacyRnd&&rndRoll(baseStones)){
			uniform_int_distribution<int>dis(0,(int)pool.size()-1);
			int pick=pool[dis(rndGen())];
			if(rndDbg())fprintf(stderr,"[rnd] legacy pick=%d,%d\n",pick/100,pick%100);
			bestMv=pick;
		}else if(pool.size()>1){
//2026-11-18 v2: 概率完全由"主搜索同深度的精确分"决定, 不再另跑 2 层浅搜打分。
//浅层打分能覆盖深搜选择(2层认为A好、13层认为B好时, 让A拿99%概率), 那等于用浅评估瞎选;
//现在只承认根层宽容窗口里被精确重算过的候选, 差超过 tol 的一律没有精确分, 概率直接 0。
//所以: 差得远 -> 池里只剩最优手, 完全不随机; 差得近 -> 按 exp(-d/T) 分配; 完全相同 -> 严格等概率。
			vector<int> xe=(fullVals.size()>1)?fullExact:lastExact;
			if(xe.size()!=pv.size())xe.assign(pv.size(),0);
			vector<int> q,qs;
			for(size_t i=0;i<pool.size();i++){
				int mv=pool[i],sv=0;bool ok=0;
				for(size_t j=0;j<pv.size();j++)
					if(pv[j].second==mv&&xe[j]){sv=pv[j].first;ok=1;break;}
				if(ok){q.push_back(mv);qs.push_back(sv);}
			}
			if((int)q.size()<2){
				if(rndDbg())fprintf(stderr,"[rnd] exact=%d (<2, no roll)\r\n",(int)q.size());
			}else{
				int nd=(int)q.size(),bs=-(1<<30);
				for(int i=0;i<nd;i++)if(qs[i]>bs)bs=qs[i];
				int T=rndTemp();
				vector<double> pp(nd,0.0);double sum=0;
				for(int i=0;i<nd;i++){
					double d=(double)(bs-qs[i])/(double)T;
					if(d>60.0)pp[i]=0.0; else pp[i]=exp(-d);
					sum+=pp[i];
				}
				if(sum<=0){
					for(int i=0;i<nd;i++)if(qs[i]==bs){bestMv=q[i];break;}
				}else{
					uniform_real_distribution<double> ud(0.0,sum);
					double r=ud(rndGen()),acc=0;int k=nd-1;
					for(int i=0;i<nd;i++){acc+=pp[i];if(r<=acc){k=i;break;}}
					if(rndDbg()){
						fprintf(stderr,"[rnd] T=%d tol=%d n=%d (exact/same-depth)\r\n",T,rndTol(),nd);
						for(int i=0;i<nd;i++)
							fprintf(stderr,"[rnd]   %d,%d sc=%d d=%d p=%.3f%s\r\n",
								q[i]/100,q[i]%100,qs[i],bs-qs[i],pp[i]/sum,i==k?"  <-pick":"");
					}
					bestMv=q[k];
				}
			}
		}
	}

	if(getenv("EVCHK")){ //增量评估自检: 缓存与全盘重算逐格比对, 错位立即报错退出
		if(!evSelfCheck()){fprintf(stderr,"[EVCHK] FAIL\n");exit(2);}
	}
	if(getenv("EVFASTCHK")){ //2026-12-16: 快速路径/快照撤销自检
		if(!evFastCheck()){fprintf(stderr,"[EVFASTCHK] FAIL\n");exit(2);}
	}
	if(getenv("DVDBG"))fprintf(stderr,"[defvcf-search] used=%d hit=%d vcfTime=%.1fms\n",defVcfUsed,defVcfHit,svVcfUs/1000.0);
	if(dbgTT())fprintf(stderr,"[tt] depth=%d nodes=%lld hit=%lld/%lld\n",
		lastDepth,sNodes,ttHits(),ttProbes());
	return bestMv;
}

// ---------- src_all/nnue.cpp ----------
//nnue.cpp -- Rapfi 架构 NNUE 推理 (mix6 / basic-nostm / line_length=11)
//2026-12-10 从 pytorch-nnue-trainer 的导出格式逆向+实测得到:
//  索引: 11格线段 -> base3低位在前 -> 查 4*3^11 表; 四方向扫描向量见 DIRR/DIRC
//  注意 dir3(反对角) 必须反向扫描 (-1,+1), 这是实测 100% 命中的结论
//  表里存的是已经过 tanh 压缩后的值(乘了 scale), 所以这里不再做 tanh
#include<bits/stdc++.h>
using namespace std;

//2026-12-10: 线长可配. 感受野由架构决定(blocks = L/2-1), 所以换 L 必须重训;
//这里只负责按同一 L 解释 bin. 默认 11 与现有权重一致, 行为不变.
#ifndef NNUE_LINE_LEN
#define NNUE_LINE_LEN 11
#endif
static const int LN=NNUE_LINE_LEN;   //线段长度
static const int HALF=LN/2;         //窗口半径 (11->5, 9->4)
constexpr int pow3c(int e){return e==0?1:3*pow3c(e-1);}
static const int SHAPE=4*pow3c(LN); //4*3^L 表条目数
static const int FD=48;          //特征维 = PC+VC
static const int PC=16;          //policy 通道数
static const int VC=32;          //value 通道数

int gNnueLoadMs=0;

static unsigned char* gBin=0;
static const short* gMap=0;      //[SHAPE][FD]
static short* gVal=0;            //2026-12-19 fast: value通道精简表(SHAPE*VC short, 64B对齐)
static int gSlopeNum[FD];        //leaky 斜率 = gSlopeNum/32768
static int gBiasInt[FD];         //激活偏置(与特征同 scale)
static float gScaleBeforeMlp=0;
static float gLrSlopeSub1[VC];
//2026-12-13: policy 头(做着法排序). 结构: depthwise3x3 -> relu -> 1x1 -> leaky
static const short* gPolW=0;   //[3][3][PC] int16, 权重 = w*conv_scale*2^15
static const short* gPolB=0;   //[PC] int16, 已乘 scale
static const short* gPolF=0;   //[PC] int16, 1x1 权重
static float gPolNeg=0,gPolPos=0; //leaky 斜率(以 scale 为单位)
static float gW1[VC][VC],gB1[VC];    //w1[i][o]: in=i, out=o
static float gW2[VC][VC],gB2[VC];
static float gW3[VC][3],gB3[3];
static float gW1T[VC][VC],gW2T[VC][VC],gW3T[3][VC]; //2026-12-19 fast: 转置布局, 内循环连续读
static bool gReady=false;
static int gP3Nnue[LN+2];
//2026-12-10: 纯计时实验用. NNUE_TBLMASK 给定时把查表下标掩码到小范围,
//只是为了让 68MB 表变成"小工作集", 用来量化"表变小能省多少"——数值会错, 不要用于实战.
static int gMapMask=0;
static int gNoIdx=0;   //纯计时实验: 跳过索引计算(用 idx=0), 分离"算索引"与"拷贝+激活"的耗时

//四个方向的扫描向量(row,col): 横 竖 主对角 反对角
static const int DIRR[4]={0,1,1,-1};
static const int DIRC[4]={1,0,1,1};

static void initP3(){
	if(gP3Nnue[0])return;
	gP3Nnue[0]=1;
	for(int i=1;i<=LN+1;i++)gP3Nnue[i]=gP3Nnue[i-1]*3;
}

//格子 digit: 0空 1自己 2对手; 出界返回 -1
static inline int cellDigit(int r,int c,int stm){
	if(r<1||r>N||c<1||c>N)return -1;
	int v=bd[r][c];
	if(v==0)return 0;
	return v==stm?1:2;
}

//(x,y) 沿 (dr,dc) 的 11 格线段 -> 表索引
static inline int lineIdx(int x,int y,int dr,int dc,int stm){
	int dig[LN],ok[LN];
	for(int k=-HALF;k<=HALF;k++){
		int d=cellDigit(x+dr*k,y+dc*k,stm);
		ok[k+HALF]=(d>=0);
		dig[k+HALF]=(d<0?0:d);
	}
	int l=0;while(l<LN&&!ok[l])l++;
	int r=0;while(r<LN&&!ok[LN-1-r])r++;
	if(l>=LN)return -1;                 //整条线段都在盘外(不可能, 防御)
	int enc=0,p=0;
	for(int i=l;i<LN-r;i++){enc+=dig[i]*gP3Nnue[p];p++;}
	if(l==0&&r==0)return enc;
	if(l==0){                           //只有后端出界
		int s=0;for(int k=LN+1-r;k<=LN;k++)s+=gP3Nnue[k];
		return s+enc;
	}
	int sf=0;for(int k=0;k<=l-2;k++)sf+=gP3Nnue[k];
	if(r==0)return 2*gP3Nnue[LN]+sf+enc*gP3Nnue[l];
	int sb=0;for(int k=LN+1-r;k<=LN-1;k++)sb+=gP3Nnue[k];
	return 3*gP3Nnue[LN]+sf+sb+enc*gP3Nnue[l];
}

static void initWinTabs();
bool nnueLoad(const char*path){
	if(gReady)return true;
	if(!path||!*path)return false;
	long long t0=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count(); //2026-12-15: 去 windows.h(GetTickCount) 以便 Botzone Linux 编译
	initP3();initWinTabs();
	FILE* f=fopen(path,"rb");
	if(!f)return false;
	fseek(f,0,SEEK_END);long n=ftell(f);fseek(f,0,SEEK_SET);
	if(n<(long)(20+SHAPE*FD*2)){fclose(f);return false;}
	gBin=(unsigned char*)malloc((size_t)n);
	if(!gBin){fclose(f);return false;}
	if(fread(gBin,1,(size_t)n,f)!=(size_t)n){fclose(f);free(gBin);gBin=0;return false;}
	fclose(f);
	unsigned int magic=0,dl=0;
	memcpy(&magic,gBin,4);
	memcpy(&dl,gBin+16,4);
	if(magic!=0xACD8CC6Au){free(gBin);gBin=0;return false;}
	size_t off=20+(size_t)dl;
	gMap=(const short*)(gBin+off);off+=(size_t)SHAPE*FD*2;
	const short* pSlope=(const short*)(gBin+off);off+=FD*2;
	const short* pBias =(const short*)(gBin+off);off+=FD*2;
	gPolW=(const short*)(gBin+off);off+=9*PC*2;   //policy_conv_weight[3][3][PC]
	gPolB=(const short*)(gBin+off);off+=PC*2;     //policy_conv_bias
	gPolF=(const short*)(gBin+off);off+=PC*2;     //policy_final_conv
	memcpy(&gPolNeg,gBin+off,4);memcpy(&gPolPos,gBin+off+4,4);off+=8; //leaky 斜率
	memcpy(&gScaleBeforeMlp,gBin+off,4);off+=4;
	memcpy(gLrSlopeSub1,gBin+off,VC*4);off+=(size_t)VC*4;
	memcpy(gW1,gBin+off,(size_t)VC*VC*4);off+=(size_t)VC*VC*4;
	memcpy(gB1,gBin+off,VC*4);off+=(size_t)VC*4;
	memcpy(gW2,gBin+off,(size_t)VC*VC*4);off+=(size_t)VC*VC*4;
	memcpy(gB2,gBin+off,VC*4);off+=(size_t)VC*4;
	memcpy(gW3,gBin+off,(size_t)VC*3*4);off+=(size_t)VC*3*4;
	off+=5*4;                           //padding
	memcpy(gB3,gBin+off,3*4);off+=3*4;
	for(int c=0;c<FD;c++){
		gSlopeNum[c]=32768+8*(int)pSlope[c];     //slope = 1 + 8*(s/32768)
		gBiasInt[c]=(int)pBias[c];
	}
	{const char*mm=getenv("NNUE_TBLMASK");if(mm)gMapMask=atoi(mm);}
	{const char*nn=getenv("NNUE_NOIDX");if(nn)gNoIdx=atoi(nn);}
	//2026-12-19 fast: value 通道拷成 64B 对齐紧凑表(每窗口恰好 1 条 cache line), 权重转置
	{
		size_t vn=(size_t)SHAPE*VC*2+64;
		unsigned char* raw=(unsigned char*)malloc(vn);
		if(raw) gVal=(short*)(((uintptr_t)raw+63)&~(uintptr_t)63);
		if(gVal) for(size_t i=0;i<(size_t)SHAPE;i++) memcpy(gVal+i*VC,gMap+i*FD+PC,(size_t)VC*2);
		for(int o=0;o<VC;o++)for(int i=0;i<VC;i++){gW1T[o][i]=gW1[i][o];gW2T[o][i]=gW2[i][o];}
		for(int k=0;k<3;k++)for(int i=0;i<VC;i++)gW3T[k][i]=gW3[i][k];
	}
	gReady=true;
	gNnueLoadMs=(int)(chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count()-t0);
	return true;
}

bool nnueReady(){return gReady;}
//2026-12-10: 默认关. NNUE=1 开启, 权重路径取 NNUEFILE(缺省 weights.bin)
static int gNnueForce=-1; //2026-12-18: 运行时开关; -1=读环境变量
bool nnueOn(){if(gNnueForce>=0)return gNnueForce!=0;static bool v=[](){const char*e=getenv("NNUE");return e&&atoi(e)!=0;}();return v;}
void nnueSetEnabled(int on){gNnueForce=on<0?-1:(on?1:0);}
static int gNnuePause=0; //2026-12-19: >0 时跳过 nnueUpdate(VCF/VCT 探针不需要神经网络评估)
void nnuePause(int on){if(on)gNnuePause++;else if(gNnuePause)gNnuePause--;}

//单方向原始特征(某点某方向 48 通道 int16)
static inline const short* dirVec(int x,int y,int d,int stm){
	int idx=lineIdx(x,y,DIRR[d],DIRC[d],stm);
	if(idx<0)return 0;
	return gMap+(size_t)idx*FD;
}
static inline const short* dirVal(int x,int y,int d,int stm){
	int idx=lineIdx(x,y,DIRR[d],DIRC[d],stm);
	if(idx<0)return 0;
	return gVal+(size_t)idx*VC;
}

void nnueFeatureDir(int stm,int d,short*out){
	if(!gReady)return;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		const short* v=dirVec(x,y,d,stm);
		int base=(x-1)*N+(y-1);
		for(int c=0;c<FD;c++)out[c*N*N+base]=v?v[c]:0;
	}
}

//四方向平均 + leaky 激活(带偏置), 结果写 flat[FD][225]
static void featureAct(int stm,int*flat){
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int acc[FD];
		for(int c=0;c<FD;c++)acc[c]=0;
		bool any=false;
		for(int d=0;d<4;d++){
			const short* v=dirVec(x,y,d,stm);
			if(!v)continue;
			any=true;
			for(int c=0;c<FD;c++)acc[c]+=v[c];
		}
		int base=(x-1)*N+(y-1);
		for(int c=0;c<FD;c++){
			int m=any?acc[c]/4:0;
			int a=(m>0)?m:(int)(((long long)m*gSlopeNum[c])>>15);
			flat[c*N*N+base]=a+gBiasInt[c];
		}
	}
}

void nnueFeature(int stm,short*out){
	if(!gReady)return;
	vector<int> flat((size_t)FD*N*N,0);
	featureAct(stm,&flat[0]);
	for(size_t i=0;i<flat.size();i++)out[i]=(short)flat[i];
}

bool nnueValueRaw(int stm,float out3[3]){
	if(!gReady)return false;
	vector<int> flat((size_t)FD*N*N,0);
	featureAct(stm,&flat[0]);
	double sum[VC];
	for(int i=0;i<VC;i++)sum[i]=0.0;
	for(int c=0;c<VC;c++){
		const int* p=&flat[(size_t)(PC+c)*N*N];
		double s=0;
		for(int i=0;i<N*N;i++)s+=p[i];
		sum[c]=s;
	}
	double x[VC];
	for(int i=0;i<VC;i++){
		double v=sum[i]/(double)(N*N)*gScaleBeforeMlp;
		x[i]=(v>0)?v:v*(1.0+gLrSlopeSub1[i]);
	}
	double h1[VC],h2[VC];
	for(int o=0;o<VC;o++){
		double s=gB1[o];
		const float* w=gW1T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*x[i];
		h1[o]=(s>0)?s:0.0;
	}
	for(int o=0;o<VC;o++){
		double s=gB2[o];
		const float* w=gW2T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*h1[i];
		h2[o]=(s>0)?s:0.0;
	}
	double t[VC];
	for(int i=0;i<VC;i++)t[i]=x[i]+h2[i];
	for(int k=0;k<3;k++){
		double s=gB3[k];
		const float* w=gW3T[k];
		for(int i=0;i<VC;i++)s+=(double)w[i]*t[i];
		out3[k]=(float)s;
	}
	return true;
}

bool nnueValue(int stm,double out3[3]){
	float r[3];
	if(!nnueValueRaw(stm,r))return false;
	double m=r[0]>r[1]?(r[0]>r[2]?r[0]:r[2]):(r[1]>r[2]?r[1]:r[2]);
	double e0=exp(r[0]-m),e1=exp(r[1]-m),e2=exp(r[2]-m);
	double s=e0+e1+e2;
	out3[0]=e0/s;out3[1]=e1/s;out3[2]=e2/s;
	return true;
}

//============== 增量累加器 (2026-12-10) ==============
//全量评估 68.8us/次 不能进搜索. 关键观察(实测推导, 不是猜):
//  1) 落子在 (x,y), 只影响 4 条方向线各 11 格 => 最多 41 个不同格子
//  2) 对其中 k!=0 的格子, 只有"沿该方向"的那一路分量变; 其它 3 路以它自己为中心, 完全不受影响
//     => 只需替换单个方向向量, 不必重算 4 路
//  3) 于是每次落/撤 = 44 次查表 + 41 次激活; 黑/白两套视角各一份(negamax 每层换边)
//  4) value 头只要 ch16..47 的全局和 => sum 可增量维护(O(1) 每个格子)
#define NCELL (N*N)
struct NAcc{
	short dirv[NCELL][4][VC];  //2026-12-19 fast11: per cell per dir raw row (value ch)
	int   dsum[NCELL][VC];      //2026-12-19 fast11: sum of 4 dir rows (int), updated incrementally
	int   flat[NCELL*VC];
	int   sum[VC];
};
static NAcc gAcc[3];           //下标 1=黑视角 2=白视角
static unsigned char gTouched[NCELL];
static int gTouchList[NCELL];

//由 dirv 重算一个格子的激活值, 并把 sum 的增量补上(只处理 value 用的 32 个通道)
#if defined(__x86_64__) || defined(__i386__)
#include<immintrin.h>
static int gActAvx2=-1;
static inline void actCellScalar(NAcc&A,int base);
__attribute__((target("avx2")))
static void applyRowAvx2(NAcc&A,int b,int d,const short*p){
	short*q=A.dirv[b][d];
	int*ds=A.dsum[b];
	for(int c=0;c<VC;c+=8){
		__m256i nv=_mm256_cvtepi16_epi32(_mm_loadu_si128((const __m128i*)(p+c)));
		__m256i ov=_mm256_cvtepi16_epi32(_mm_loadu_si128((const __m128i*)(q+c)));
		__m256i dv=_mm256_add_epi32(_mm256_loadu_si256((const __m256i*)(ds+c)),_mm256_sub_epi32(nv,ov));
		_mm256_storeu_si256((__m256i*)(ds+c),dv);
		_mm_storeu_si128((__m128i*)(q+c),_mm_loadu_si128((const __m128i*)(p+c)));
	}
}
__attribute__((target("avx2")))
static void actCellAvx2(NAcc&A,int base){
	const int*ds=A.dsum[base];
	int* o=A.flat+base*VC;
	const int*sl=gSlopeNum+PC;const int*bi=gBiasInt+PC;
	const __m256i three=_mm256_set1_epi32(3);
	for(int c=0;c<VC;c+=8){
		__m256i s=_mm256_loadu_si256((const __m256i*)(ds+c));
		__m256i m=_mm256_srai_epi32(_mm256_add_epi32(s,_mm256_and_si256(_mm256_srai_epi32(s,31),three)),2);
		__m256i slv=_mm256_loadu_si256((const __m256i*)(sl+c));
		__m256i negv=_mm256_srai_epi32(_mm256_mullo_epi32(m,slv),15);
		__m256i signm=_mm256_srai_epi32(m,31);
		__m256i a=_mm256_blendv_epi8(m,negv,signm);
		__m256i nv=_mm256_add_epi32(a,_mm256_loadu_si256((const __m256i*)(bi+c)));
		__m256i ov=_mm256_loadu_si256((const __m256i*)(o+c));
		__m256i sv=_mm256_add_epi32(_mm256_loadu_si256((const __m256i*)(A.sum+c)),_mm256_sub_epi32(nv,ov));
		_mm256_storeu_si256((__m256i*)(A.sum+c),sv);
		_mm256_storeu_si256((__m256i*)(o+c),nv);
	}
}
static inline void actCell(NAcc&A,int base){
	if(gActAvx2<0){__builtin_cpu_init();gActAvx2=__builtin_cpu_supports("avx2")?1:0;}
	if(gActAvx2)actCellAvx2(A,base);else actCellScalar(A,base);
}
#else
static inline void actCell(NAcc&A,int base){actCellScalar(A,base);}
#endif
static inline void applyRowScalar(NAcc&A,int b,int d,const short*p){
	short*q=A.dirv[b][d]; int*ds=A.dsum[b];
	for(int c=0;c<VC;c++){int nv=p[c];int ov=q[c];ds[c]+=nv-ov;q[c]=(short)nv;}
}
static inline void actCellScalar(NAcc&A,int base){
	const int*ds=A.dsum[base];
	int* o=A.flat+base*VC;
	const int*sl=gSlopeNum+PC,*bi=gBiasInt+PC;
	for(int c=0;c<VC;c++){
		int m=ds[c]/4;
		int a=(m>0)?m:((m*sl[c])>>15);
		int nv=a+bi[c];
		A.sum[c]+=nv-o[c];
		o[c]=nv;
	}
}

//2026-12-19 fast3: per (side,dir,cell) window index cache; refreshed line-by-line on move
static int gWinIdx[2][4][NCELL];
static int gPow3Tab[LN+4];
static int gSfTab[LN+2],gSbTab[LN+2],gS0Tab[LN+2];
static bool gWinTabInit=false;
static short gNbBase[NCELL][4][2*HALF+1]; //2026-12-19 fast7: 预计算邻格 base 下标(-1=出界), 免去每次 update 的坐标算术
static unsigned char gWinUpdCnt[NCELL][4];
static unsigned short gWinUpdCell[NCELL][4][2*HALF+1];
static int gWinUpdPow[NCELL][4][2*HALF+1];
static void initWinTabs(){
	if(gWinTabInit)return;
	gWinTabInit=true;
	initP3();
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int b=(x-1)*N+(y-1);
		for(int d=0;d<4;d++)for(int k=-HALF;k<=HALF;k++){
			int cx=x+DIRR[d]*k,cy=y+DIRC[d]*k;
			gNbBase[b][d][k+HALF]=(cx>=1&&cx<=N&&cy>=1&&cy<=N)?(short)((cx-1)*N+(cy-1)):-1;
		}
	}
	gPow3Tab[0]=1;
	for(int i=1;i<LN+4;i++)gPow3Tab[i]=gPow3Tab[i-1]*3;
	for(int l=0;l<=LN;l++){
		int sf=0;for(int k=0;k<=l-2;k++)sf+=gPow3Tab[k];gSfTab[l]=sf;
		int s0=0;for(int k=LN+1-l;k<=LN;k++)s0+=gPow3Tab[k];gS0Tab[l]=s0;
		int sb=0;for(int k=LN+1-l;k<=LN-1;k++)sb+=gPow3Tab[k];gSbTab[l]=sb;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int xb=(x-1)*N+(y-1);
		for(int d=0;d<4;d++){
			int dr=DIRR[d],dc=DIRC[d];
			int sx=x,sy=y;
			while(true){int nx=sx-dr,ny=sy-dc;if(nx<1||nx>N||ny<1||ny>N)break;sx=nx;sy=ny;}
			int cells[2*N+2],L=0,p=-1;
			for(int cx=sx,cy=sy;cx>=1&&cx<=N&&cy>=1&&cy<=N;cx+=dr,cy+=dc){
				if(cx==x&&cy==y)p=L;
				cells[L++]=(cx-1)*N+(cy-1);
			}
			int t0=p-HALF;if(t0<0)t0=0;
			int t1=p+HALF;if(t1>L-1)t1=L-1;
			int cnt=0;
			for(int t=t0;t<=t1;t++){
				int k=p-t+HALF;
				gWinUpdCell[xb][d][cnt]=(unsigned short)cells[t];
				gWinUpdPow[xb][d][cnt]=gPow3Tab[k];
				cnt++;
			}
			gWinUpdCnt[xb][d]=(unsigned char)cnt;
		}
	}
}
// refresh window indices of all cells on the line through (x,y) in dir d, side s
static void rebuildWinLine(int x,int y,int d,int s){
	int dr=DIRR[d],dc=DIRC[d];
	int sx=x,sy=y;
	while(true){
		int nx=sx-dr,ny=sy-dc;
		if(nx<1||nx>N||ny<1||ny>N)break;
		sx=nx;sy=ny;
	}
	int dig[2*N+2],cells[2*N+2],L=0;
	for(int cx=sx,cy=sy;cx>=1&&cx<=N&&cy>=1&&cy<=N;cx+=dr,cy+=dc){
		int v=bd[cx][cy];
		dig[L]=(v==0?0:(v==s?1:2));
		cells[L]=(cx-1)*N+(cy-1);
		L++;
	}
	int*dst=gWinIdx[s-1][d];
	int b0=(L-1<HALF)?(L-1):HALF;
	int enc=0;
	for(int k=b0;k>=0;k--)enc=enc*3+dig[k];
	for(int t=0;t<L;t++){
		int a=t-HALF;if(a<0)a=0;
		int b=t+HALF;if(b>L-1)b=L-1;
		int l=a-(t-HALF);
		int r=(t+HALF)-b;
		int idx;
		if(l==0&&r==0)idx=enc;
		else if(l==0)idx=gS0Tab[r]+enc;
		else if(r==0)idx=2*gPow3Tab[LN]+gSfTab[l]+enc*gPow3Tab[l];
		else idx=3*gPow3Tab[LN]+gSfTab[l]+gSbTab[r]+enc*gPow3Tab[l];
		dst[cells[t]]=idx;
		if(t+1<L){
			int na=t+1-HALF;if(na<0)na=0;
			int nb=t+1+HALF;if(nb>L-1)nb=L-1;
			if(na==a&&nb==b+1)enc+=dig[nb]*gPow3Tab[nb-a];
			else if(na==a+1&&nb==b+1)enc=(enc-dig[a])/3+dig[nb]*gPow3Tab[nb-na];
			else if(na==a+1&&nb==b)enc=(enc-dig[a])/3;
			else{enc=0;for(int k=nb;k>=na;k--)enc=enc*3+dig[k];}
		}
	}
}
void nnueReset(int stm){
	(void)stm;
	if(!gReady)return;
	initWinTabs();
	for(int s=1;s<=2;s++){
		NAcc&A=gAcc[s];
		memset(&A,0,sizeof(NAcc));
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			int base=(x-1)*N+(y-1);
			for(int d=0;d<4;d++){
				const short*p=dirVal(x,y,d,s);
				short*q=A.dirv[base][d];
				if(p){for(int c=0;c<VC;c++)q[c]=p[c];}
			}
		}
		for(int d=0;d<4;d++)for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			int idx=lineIdx(x,y,DIRR[d],DIRC[d],s);
			gWinIdx[s-1][d][(x-1)*N+(y-1)]=idx<0?0:idx;
		}
		for(int base=0;base<NCELL;base++){
			int*ds=A.dsum[base];
			for(int c=0;c<VC;c++)ds[c]=A.dirv[base][0][c]+A.dirv[base][1][c]+A.dirv[base][2][c]+A.dirv[base][3][c];
			actCell(A,base);
		}   //flat/sum 从 0 起步, 增量即绝对值
	}
}

//棋盘已改变(落子或撤子)后调用; 落子和撤子对累加器是同一个操作
//2026-12-10: 两趟式 + 预取. 瓶颈实测是 68MB 表的随机访问(每节点 88 次),
//串行"算索引->立刻拷贝"会把内存延迟全暴露出来; 先一次性算出所有索引并发预取,
//再统一拷贝, 让多次 miss 并行重叠.
struct NEnt{int base;int d;const short* p;};
static long long gCycUpd=0,gCycEval=0,gCntUpd=0,gCntEval=0;
static inline long long nRdtsc(){unsigned lo,hi;__asm__ __volatile__("rdtsc":"=a"(lo),"=d"(hi));return ((long long)hi<<32)|lo;}
static int gStat=[](){const char*e=getenv("NNUE_STAT");return e?atoi(e):0;}();
struct NNStatPrint{~NNStatPrint(){if(gStat)fprintf(stderr,"[nstat] upd_cyc=%lld upd_calls=%lld eval_cyc=%lld eval_calls=%lld\n",gCycUpd,gCntUpd,gCycEval,gCntEval);}};
static NNStatPrint gNNStatPrint;
#if defined(__x86_64__) || defined(__i386__)
struct NNEnt{const short* p; short* q; int base; int d;};
//2026-12-19 fast7: 全 AVX2 窗口拷贝(2x32B) + 预计算邻格表, 替代旧的逐项边界检查/SSE拷贝
__attribute__((target("avx2")))
static void nnueApplyAvx2(int x,int y){
	int xb=(x-1)*N+(y-1);
	NNEnt ent[2][4*(2*HALF+1)];
	int cnt[2]={0,0};
	for(int s=1;s<=2;s++){
		NNEnt*E=ent[s-1]; int n=0;
		for(int d=0;d<4;d++){
			const short* nb=gNbBase[xb][d];
			const int* wi=&gWinIdx[s-1][d][0];
			for(int j=0;j<2*HALF+1;j++){
				int b=nb[j]; if(b<0)continue;
				int idx=wi[b]; if(gMapMask)idx&=gMapMask;
				E[n].p=gVal+(size_t)idx*VC;
				E[n].q=gAcc[s].dirv[b][d];
				E[n].base=b; E[n].d=d; n++;
			}
		}
		cnt[s-1]=n;
	}
	for(int s=0;s<2;s++)for(int i=0;i<cnt[s];i++)__builtin_prefetch(ent[s][i].p,0,3);
	for(int s=1;s<=2;s++){
		NAcc&A=gAcc[s];
		NNEnt*E=ent[s-1]; int n=cnt[s-1],nt=0;
		for(int i=0;i<n;i++){
			applyRowAvx2(A,E[i].base,E[i].d,E[i].p);
			int b=E[i].base;
			if(!gTouched[b]){gTouched[b]=1;gTouchList[nt++]=b;}
		}
		for(int i=0;i<nt;i++){actCellAvx2(A,gTouchList[i]);gTouched[gTouchList[i]]=0;}
	}
}
#endif
static inline void winIdxApply(int x,int y,int color,int isPut){
	int xb=(x-1)*N+(y-1);
	int sgn=isPut?1:-1;
	int dd1=sgn*((color==1)?1:2);
	int dd2=sgn*((color==2)?1:2);
	for(int d=0;d<4;d++){
		int n=gWinUpdCnt[xb][d];
		const unsigned short*cl=gWinUpdCell[xb][d];
		const int*pw=gWinUpdPow[xb][d];
		int*w1=gWinIdx[0][d];
		int*w2=gWinIdx[1][d];
		for(int i=0;i<n;i++){
			w1[cl[i]]+=dd1*pw[i];
			w2[cl[i]]+=dd2*pw[i];
		}
	}
}
void nnueUpdate(int x,int y,int color,int isPut){
	if(!gReady)return;
	long long _t0=gStat?nRdtsc():0;
	static int gNoUpd=[](){const char*e=getenv("NNUE_NOUPD");return e?atoi(e):0;}(); //debug: skip accum update
	if(gNoUpd)return;
	if(gNnuePause){if(gStat){gCycUpd+=nRdtsc()-_t0;gCntUpd++;}return;} //2026-12-19 fast10: skip winIdxApply during pause (VCF/VCT put/undo are paired, net zero)
	winIdxApply(x,y,color,isPut); //2026-12-19: skip accum update during VCF/VCT (win idx still refreshed)
#if defined(__x86_64__) || defined(__i386__)
	if(gActAvx2<0){__builtin_cpu_init();gActAvx2=__builtin_cpu_supports("avx2")?1:0;}
	if(gActAvx2){nnueApplyAvx2(x,y);if(gStat){gCycUpd+=nRdtsc()-_t0;gCntUpd++;}return;}
#endif
	static NEnt ent[2][4*(2*HALF+1)];
	int cnt[2]={0,0};
	for(int s=1;s<=2;s++){
		NEnt*E=ent[s-1];
		int n=0;
		for(int d=0;d<4;d++){
			int dr=DIRR[d],dc=DIRC[d];
			for(int k=-HALF;k<=HALF;k++){
				int cx=x+dr*k,cy=y+dc*k;
				if(cx<1||cx>N||cy<1||cy>N)continue;
				int idx=gWinIdx[s-1][d][(cx-1)*N+(cy-1)];
				if(gMapMask)idx&=gMapMask;
				E[n].base=(cx-1)*N+(cy-1);
				E[n].d=d;
				E[n].p=gVal+(size_t)idx*VC;
				n++;
			}
		}
		cnt[s-1]=n;
	}
	for(int s=0;s<2;s++)for(int i=0;i<cnt[s];i++)__builtin_prefetch(ent[s][i].p,0,3);
	for(int s=1;s<=2;s++){
		NAcc&A=gAcc[s];
		NEnt*E=ent[s-1];
		int n=cnt[s-1],nt=0;
		for(int i=0;i<n;i++){
			applyRowScalar(A,E[i].base,E[i].d,E[i].p);
			int b=E[i].base;
			if(!gTouched[b]){gTouched[b]=1;gTouchList[nt++]=b;}
		}
		for(int i=0;i<nt;i++){actCell(A,gTouchList[i]);gTouched[gTouchList[i]]=0;}
	}
	if(gStat){gCycUpd+=nRdtsc()-_t0;gCntUpd++;}
}

//把 32 维输入过 MLP 得到 3 个 logit
#if defined(__x86_64__) || defined(__i386__)
__attribute__((target("avx2")))
static void fwdXAvx2(const double*x,float out3[3]){
	double h1[VC],h2[VC],t[VC];
	const __m256d z=_mm256_setzero_pd();
	for(int o=0;o<VC;o+=8){
		__m256d a0=_mm256_cvtps_pd(_mm_loadu_ps(gB1+o));
		__m256d a1=_mm256_cvtps_pd(_mm_loadu_ps(gB1+o+4));
		for(int i=0;i<VC;i++){
			__m256d xi=_mm256_set1_pd(x[i]);
			a0=_mm256_add_pd(a0,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW1[i][o]))));
			a1=_mm256_add_pd(a1,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW1[i][o+4]))));
		}
		_mm256_storeu_pd(h1+o,_mm256_max_pd(a0,z));
		_mm256_storeu_pd(h1+o+4,_mm256_max_pd(a1,z));
	}
	for(int o=0;o<VC;o+=8){
		__m256d a0=_mm256_cvtps_pd(_mm_loadu_ps(gB2+o));
		__m256d a1=_mm256_cvtps_pd(_mm_loadu_ps(gB2+o+4));
		for(int i=0;i<VC;i++){
			__m256d xi=_mm256_set1_pd(h1[i]);
			a0=_mm256_add_pd(a0,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW2[i][o]))));
			a1=_mm256_add_pd(a1,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW2[i][o+4]))));
		}
		_mm256_storeu_pd(h2+o,_mm256_max_pd(a0,z));
		_mm256_storeu_pd(h2+o+4,_mm256_max_pd(a1,z));
	}
	for(int i=0;i<VC;i++)t[i]=x[i]+h2[i];
	for(int k=0;k<3;k++){
		double s=gB3[k];
		for(int i=0;i<VC;i++)s+=(double)gW3[i][k]*t[i];
		out3[k]=(float)s;
	}
}
#endif
static void fwdX(const double*x,float out3[3]){
#if defined(__x86_64__) || defined(__i386__)
	if(gActAvx2<0){__builtin_cpu_init();gActAvx2=__builtin_cpu_supports("avx2")?1:0;}
	if(gActAvx2){fwdXAvx2(x,out3);return;}
#endif
	double h1[VC],h2[VC];
	for(int o=0;o<VC;o++){
		double s=gB1[o];
		const float* w=gW1T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*x[i];
		h1[o]=(s>0)?s:0.0;
	}
	for(int o=0;o<VC;o++){
		double s=gB2[o];
		const float* w=gW2T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*h1[i];
		h2[o]=(s>0)?s:0.0;
	}
	for(int k=0;k<3;k++){
		double s=gB3[k];
		const float* w=gW3T[k];
		for(int i=0;i<VC;i++)s+=(double)w[i]*(x[i]+h2[i]);
		out3[k]=(float)s;
	}
}

static void softmax3(const float r[3],double*out3){
	double m=r[0]>r[1]?(r[0]>r[2]?r[0]:r[2]):(r[1]>r[2]?r[1]:r[2]);
	double e0=exp(r[0]-m),e1=exp(r[1]-m),e2=exp(r[2]-m);
	double s=e0+e1+e2;
	out3[0]=e0/s;out3[1]=e1/s;out3[2]=e2/s;
}

static inline int evalFromWinrate(double w){
	if(w<1e-4)w=1e-4;
	if(w>1.0-1e-4)w=1.0-1e-4;
	static int gain=[](){const char*e=getenv("NNUEGAIN");int v=e?atoi(e):3200;return v<1?1:v;}();
	double ev=(double)gain*log(w/(1.0-w));
	if(ev>20000)ev=20000;
	if(ev<-20000)ev=-20000;
	return (int)ev;
}

bool nnueValueAcc(int stm,double out3[3]){
	if(!gReady||stm<1||stm>2)return false;
	const NAcc&A=gAcc[stm];
	double x[VC];
	for(int i=0;i<VC;i++){
		double v=(double)A.sum[i]/(double)NCELL*gScaleBeforeMlp;
		x[i]=(v>0)?v:v*(1.0+gLrSlopeSub1[i]);
	}
	float r[3];fwdX(x,r);softmax3(r,out3);
	return true;
}

int nnueEvalAcc(int stm){
	long long _t0=gStat?nRdtsc():0;
	double p[3];
	if(!nnueValueAcc(stm,p))return 0;
	int _r=evalFromWinrate((p[0]-p[1]+1.0)*0.5);
	if(gStat){gCycEval+=nRdtsc()-_t0;gCntEval++;}
	return _r;
}

//2026-12-13: 根节点 policy 头打分(只用于着法排序, 量纲无意义, 只看相对大小)
//结构与训练端一致: 4方向查表和 -> /4 -> leaky(+bias) -> depthwise3x3(pad=1,零填充)
//                  -> relu -> 1x1 -> leaky
bool nnuePolicyRoot(int stm,float out[]){
	if(!gReady||!gPolW||stm<1||stm>2)return false;
	static float pol[N*N][PC];
	static float cv[N*N][PC];
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int s[PC];
		for(int c=0;c<PC;c++)s[c]=0;
		for(int d=0;d<4;d++){
			int idx=lineIdx(x,y,DIRR[d],DIRC[d],stm);
			if(idx<0)continue;
			const short*p=gMap+(size_t)idx*FD;   //前 PC 个通道即 policy 特征
			for(int c=0;c<PC;c++)s[c]+=p[c];
		}
		float*o=pol[(x-1)*N+(y-1)];
		for(int c=0;c<PC;c++){
			int m=s[c]/4;
			int a=(m>0)?m:(int)(((long long)m*gSlopeNum[c])>>15);
			o[c]=(float)(a+gBiasInt[c]);
		}
	}
	for(int x=0;x<N;x++)for(int y=0;y<N;y++){
		float*o=cv[x*N+y];
		for(int c=0;c<PC;c++){
			long long acc=0;
			for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
				int nx=x+dx,ny=y+dy;
				if(nx<0||nx>=N||ny<0||ny>=N)continue;
				acc+=(long long)gPolW[((dy+1)*3+(dx+1))*PC+c]*(long long)pol[nx*N+ny][c];
			}
			int v=(int)(acc>>15)+(int)gPolB[c];
			o[c]=(v>0)?(float)v:0.0f;   //relu
		}
	}
	for(int i=0;i<N*N;i++){
		long long s=0;
		for(int c=0;c<PC;c++)s+=(long long)gPolF[c]*(long long)cv[i][c];
		double v=(double)s;
		out[i]=(float)(v>0?v*gPolPos:v*gPolNeg);
	}
	return true;
}

//胜率 -> 评估分: Rapfi 用 eval = 200*logit(winrate)
int nnueEval(int stm){
	double p[3];
	if(!nnueValue(stm,p))return 0;
	double w=(p[0]-p[1]+1.0)*0.5;
	if(w<1e-4)w=1e-4;
	if(w>1.0-1e-4)w=1.0-1e-4;
	static int gain=[](){const char*e=getenv("NNUEGAIN");int v=e?atoi(e):3200;return v<1?1:v;}();
	double ev=(double)gain*log(w/(1.0-w));
	if(ev>20000)ev=20000;
	if(ev<-20000)ev=-20000;
	return (int)ev;
}

// ---------- src_all/main_botzone.cpp ----------
// ===== Botzone 适配层 =====
// 平台    : botzone.org.cn  Gomoku（freestyle，无禁手，15x15）
// 协议    : 单行 JSON 进 / 单行 JSON 出，每回合进程重启一次
// 坐标    : 平台 0-based (x,y)；引擎内部 1-based，双向 +/-1
// 回合语义: requests[i] 是第 i 回合平台给我的信息（对手落子，执黑首回合为 -1,-1）
//           responses[i] 是第 i 回合我给出的落子
// 注意    : 平台限制单核 / 1 秒 / 256MB，这里给搜索留 860ms（首回合 1600ms，平台放宽一倍）

#include <bits/stdc++.h>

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

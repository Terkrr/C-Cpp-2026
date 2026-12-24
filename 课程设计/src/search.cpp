#include<bits/stdc++.h>
static float gRootPol[225];
static bool gRootPolOn=false;
static int gPolShallowDep=[](){const char*e=getenv("POLSHALLOW");return e?atoi(e):2;}();
static int gPolKeepOn=[](){const char*e=getenv("POLKEEP");return e?atoi(e):1;}(); //2026-12-24 3bat90j A29:B50:D11 p=0.012, POLKEEP=0 off
static double gPolKeepT=[](){const char*e=getenv("POLKEEPT");return e?atof(e):-2.0;}();
using namespace std;
#include"threat.h"
#include"vcf.h"
#include"vct.h"
#include"eval.h"
#include"tt.h"
#include"search.h"
#include"nnue.h"
#include"rawpolicy.h"   //2026-12-10: NNUE=1 时载入权重并维护增量累加器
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
		if(st!=baseStones+ply)printf("[desync] ply=%d stones=%d expect=%d\n",ply,st,baseStones+ply);
		//哈希一致性:增量维护的 key 必须等于按盘面重算的 key。
		//这一条错了不会崩,只会让 TT 悄悄返回别的局面的分数(最阴险的 bug)
		unsigned long long save=ttKey;
		ttSyncKey();
		if(save!=ttKey)printf("[hashdesync] ply=%d inc=%llx calc=%llx\n",ply,save,ttKey);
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
		if(sdbgOn()&&ply==1)printf("  [p1] move(%d,%d) val=%d best=%d\n",m/100,m%100,val,best);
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

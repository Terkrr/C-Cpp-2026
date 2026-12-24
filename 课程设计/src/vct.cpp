#include<bits/stdc++.h>
using namespace std;
#include"threat.h"
#include"vcf.h"
#include"eval.h"   //2026-11-01: vct 改动 bd 必须同步评估缓存, 否则 winPoint 读脏缓存 -> 假杀
#include"nnue.h"  //2026-12-19: VCT 期间暂停 NNUE 累加器更新
#include"vct.h"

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

#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"tt.h"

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

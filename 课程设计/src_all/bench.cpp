#include<bits/stdc++.h>
using namespace std;
//开局库命中统计(自对弈脱库分析用)
int gCurPly=0,gLastBookPly=0,gFirstBookPly=0;
#include"board.h"
#include"threat.h"
#include"eval.h"
#include"search.h"
#include"pb.h"
//自对弈/对基准基准测试台
//用法: bench [-ta ms] [-da dep] [-tb ms] [-db dep] [-n 局数] [-ga] [-gb]
//            [-r 开局随机度] [-noBook] [-v]
//  A=黑方配置(ta/da)  B=白方配置(tb/db)  -ga/-gb 该方改用1层贪心基准AI
//  -r k: 白1在中心k格内随机(0=固定天元正下方),制造开局多样性
//  -noBook: 双方都不用开局库
//输出: 每局胜者/手数/耗时,汇总 A执黑战绩 + A执白战绩(交替执色)
struct Cfg{
	int t,d;
	bool greedy;
	bool antiBook; //白方启用反库(查黑库剔除送杀点)
	int ext;       //1=该方改用外部 pbrain 引擎(Rapfi等),用于真实基准
	string exe,wd; //外部引擎路径与工作目录(模型文件所在处)
	const char*name;
};
Cfg A,B;
PbEngine EA,EB;
//Gomocup 官方开局表(Piskvork openings.txt):每行一个相对天元的落子序列,黑白交替
//用途:替代"白1随机"作为标准开局,保证基准可复现、与 Gomocup 口径一致、无颜色偏置
//注意:它只是"开局多样性样本",不含任何分数或胜负标注,不是着法评价库
vector<vector<int> > OPENINGS;
int loadOpenings(const char*fn){
	FILE*f=fopen(fn,"r");
	if(!f)return 0;
	char buf[512];
	while(fgets(buf,sizeof buf,f)){
		vector<int>seq;
		char*p=buf;
		while(*p){
			while(*p&&!isdigit((unsigned char)*p)&&*p!='-')p++;
			if(!*p)break;
			int dx=strtol(p,&p,10);
			while(*p&&(*p==','||*p==' '))p++;
			if(!*p)break;
			int dy=strtol(p,&p,10);
			int x=8+dx,y=8+dy;
			if(x<1||x>N||y<1||y>N)break;
			seq.push_back(x*100+y);
		}
		if(seq.size()>=2)OPENINGS.push_back(seq); /* 2手开局(天元+白应手)必须收, 否则整个开局表被丢弃 */
	}
	fclose(f);
	return (int)OPENINGS.size();
} //A/B 各自的外部引擎进程(整局复用,不要每步重启,模型加载要300ms+)
long long totNodes=0;
int maxMoveMs=0,totMoveMs=0,totMoves=0;
int gLastPlies=0; //上一局总手数(含开局摆子), 用于"能撑多少手"指标
int bookHits=0,antiHits=0;
//1层贪心基准AI:不看搜索,只按"己方棋型价值+0.9倍对方棋型价值"取最大点
//虽弱但会成五/会堵四,用作最低强度门槛(对局中若输给它说明评估或合法性有bug)
static long long gMsA=0,gMsB=0,gNstA=0,gNstB=0;
static int gMxA=0,gMxB=0;

int greedyMove(int c){
	int bestV=-1<<30,bestM=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		bool near=0;
		for(int d=0;d<4&&!near;d++)for(int s=-1;s<=1;s+=2){
			int nx=x+dx[d]*s,ny=y+dy[d]*s;
			if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny])near=1;
		}
		if(!near)continue;
		int v=pointVal(x,y,c)+pointVal(x,y,3-c)*9/10;
		v-=abs(x-(N+1)/2)*2+abs(y-(N+1)/2)*2; //同分靠中心
		if(v>bestV){bestV=v;bestM=x*100+y;}
	}
	return bestM;
}
//一方行棋:库优先(仅黑方)=>搜索;返回着法,耗时写回usedMs,分数写回outSc
int thinkMove(const Cfg&cf,int&usedMs,int&outSc){
	int c=pl;outSc=0;
	if(cf.ext){ //外部引擎:黑白由棋盘决定,不用传 c
		chrono::steady_clock::time_point s=chrono::steady_clock::now();
		PbEngine&e=(&cf==&A)?EA:EB;
		int mv=pbThink(e,cf.t+30000);
		usedMs=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-s).count();
	{ bool isA=((&cf)==&A); (isA?gMsA:gMsB)+=usedMs; (isA?gNstA:gNstB)++; if(isA){if((int)usedMs>gMxA)gMxA=(int)usedMs;}else{if((int)usedMs>gMxB)gMxB=(int)usedMs;} }
		return mv;
	}
	if(cf.greedy){
		chrono::steady_clock::time_point s=chrono::steady_clock::now();
		int mv=greedyMove(c);
		usedMs=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-s).count();
	{ bool isA=((&cf)==&A); (isA?gMsA:gMsB)+=usedMs; (isA?gNstA:gNstB)++; if(isA){if((int)usedMs>gMxA)gMxA=(int)usedMs;}else{if((int)usedMs>gMxB)gMxB=(int)usedMs;} }
		return mv;
	}
	//2026-10-28: 开局库整体移除, 全部交给搜索
	int sc=0;
	chrono::steady_clock::time_point s=chrono::steady_clock::now();
	int mv=searchBest(cf.d,3000000,cf.t,sc);
	rootBan.clear();
	usedMs=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-s).count();
	{ bool isA=((&cf)==&A); (isA?gMsA:gMsB)+=usedMs; (isA?gNstA:gNstB)++; if(isA){if((int)usedMs>gMxA)gMxA=(int)usedMs;}else{if((int)usedMs>gMxB)gMxB=(int)usedMs;} }
	outSc=sc;
	return mv;
}
//随机数:固定种子,保证整套基准可复现
mt19937 rng; //种子由 -seed 指定:多进程并行跑不同种子才能得到独立样本
int randWhite1(int r){ //白1随机:中心r格方框内的空点
	if(r<=0){int x=8,y=9;return legal(x,y)?x*100+y:0;}
	vector<int>v;
	for(int x=8-r;x<=8+r;x++)for(int y=8-r;y<=8+r;y++)
		if(legal(x,y)&&!(x==8&&y==8))v.push_back(x*100+y);
	if(v.empty())return 0;
	return v[rng()%v.size()];
}
//下完一局:返回胜者颜色(1黑 2白 0和棋 -1违规/异常)
//aIsBlack: A方是否执黑(固定颜色对比用;测强度必须固定颜色,交替执色会被先手优势淹没)
int playGame(int r,bool verbose,string&log,bool aIsBlack,int openIdx=-1){
	clr();
	log.clear();
	pbHistClear();
	int moves=0;
	gCurPly=0;gLastBookPly=0;gFirstBookPly=0;
	if(openIdx>=0&&openIdx<(int)OPENINGS.size()){ //按标准开局摆前几手
		const vector<int>&sq=OPENINGS[openIdx];
		for(int i=0;i<(int)sq.size();i++){
			int m=sq[i];
			if(bd[m/100][m%100])break;
			bd[m/100][m%100]=(i%2==0)?1:2;
			pbHistPush(m);
			pl=3-(i%2==0?1:2);
			moves++;
			if(win(m/100,m%100))return (i%2==0)?1:2;
		}
		pl=(moves%2==0)?1:2;
	}
	Cfg&cfB=aIsBlack?A:B;   //执黑的一方
	Cfg&cfW=aIsBlack?B:A;   //执白的一方
	while(1){
		bool full=1;
		for(int x=1;x<=N&&full;x++)for(int y=1;y<=N;y++)if(!bd[x][y]){full=0;break;}
		if(full){gLastPlies=moves;return 0;}
		int me=pl;
		int mv=0,used=0,sc=0;
		gCurPly=moves+1; //本手是第几手(1-based), 库统计用
		if(moves==1){ //白1特殊处理:直接随机(开局多样性),不耗搜索
			mv=randWhite1(r);
		}else{
			mv=thinkMove(me==1?cfB:cfW,used,sc);
		}
		if(mv==0||!legal(mv/100,mv%100)){
			char b[64];sprintf(b,"[违规:无着法或非法点 %d]",mv);log+=b;
			gLastPlies=moves;return -1;
		}
		put(mv/100,mv%100);
		pbHistPush(mv);
		moves++;
		totMoves++;totMoveMs+=used;
		if(used>maxMoveMs)maxMoveMs=used;
		char b[64];
		if(verbose)sprintf(b,"%c(%d,%d)[d%d %lldn %dms s%d] ",me==1?'B':'W',mv/100,mv%100,lastDepth,sNodes,used,sc);
		else sprintf(b,"%c(%d,%d) ",me==1?'B':'W',mv/100,mv%100);
		log+=b;
		if(win(mv/100,mv%100)){gLastPlies=moves;return me;}
		if(moves>N*N){gLastPlies=moves;return 0;}
	}
}
extern long long gVctCalls,gVctHits,gVctUs;
int main(int argc,char**argv){
	A.t=800;A.d=8;A.greedy=0;A.antiBook=0;A.ext=0;A.name="A";
	B.t=800;B.d=8;B.greedy=0;B.antiBook=0;B.ext=0;B.name="B";
	int games=4,r=1,seed=20261026;
	bool useBook=0,verbose=0; //默认不用库(实测有害);-book 打开做研究
	char fixedColor=0; //'b'=A固定执黑 'w'=A固定执白 0=交替
	string openFile="../books/openings.txt"; //Gomocup 标准开局表;空=退回白1随机
	for(int i=1;i<argc;i++){
		string a=argv[i];
		if(a=="-ta"&&i+1<argc)A.t=atoi(argv[++i]);
		else if(a=="-da"&&i+1<argc)A.d=atoi(argv[++i]);
		else if(a=="-tb"&&i+1<argc)B.t=atoi(argv[++i]);
		else if(a=="-db"&&i+1<argc)B.d=atoi(argv[++i]);
		else if(a=="-ga")A.greedy=1;
		else if(a=="-gb")B.greedy=1;
		else if(a=="-wba")A.antiBook=1;
		else if(a=="-wb")B.antiBook=1;
		else if(a=="-n"&&i+1<argc)games=atoi(argv[++i]);
		else if(a=="-r"&&i+1<argc)r=atoi(argv[++i]);
		else if(a=="-noBook")useBook=0;
		else if(a=="-book")useBook=1;
		else if(a=="-v")verbose=1;
		else if(a=="-ca"&&i+1<argc)fixedColor=argv[++i][0]; //固定A执色:b/w
		else if(a=="-seed"&&i+1<argc)seed=atoi(argv[++i]);
		else if(a=="-openings"&&i+1<argc){openFile=argv[++i];}
		else if(a=="-noopen"){openFile.clear();}
		else if(a=="-xa"&&i+1<argc){A.ext=1;A.exe=argv[++i];}
		else if(a=="-xb"&&i+1<argc){B.ext=1;B.exe=argv[++i];}
	}
	//外部引擎工作目录=exe 所在目录(模型/配置在那里)
	for(int k=0;k<2;k++){
		Cfg&c=k?B:A;
		if(!c.ext)continue;
		size_t sl=c.exe.find_last_of("/\\");
		c.wd=(sl==string::npos)?string("."):c.exe.substr(0,sl);
	}
	rng.seed(seed);
	if(!openFile.empty()){
		int n=loadOpenings(openFile.c_str());
		if(!n)printf("[警告] 开局表读取失败或为空: %s -> 退回白1随机\n",openFile.c_str());
		else printf("标准开局表: %d 个开局 (%s)\n",n,openFile.c_str());
	}
	if(A.ext){
		if(pbStart(EA,A.exe,A.wd,15,A.t,1)){printf("[FATAL] A 外部引擎启动失败: %s\n",A.exe.c_str());return 1;}
	}
	if(B.ext){
		if(pbStart(EB,B.exe,B.wd,15,B.t,1)){printf("[FATAL] B 外部引擎启动失败: %s\n",B.exe.c_str());return 1;}
	}
	int bookN=0; //开局库已移除
	printf("=== BENCH ===\n");
	printf("A: %s t=%dms | B: %s t=%dms | 库:%d条\n",
		A.ext?A.exe.c_str():(A.greedy?"贪心基准":"自研引擎"),A.t,
		B.ext?B.exe.c_str():(B.greedy?"贪心基准":"自研引擎"),B.t,bookN);
	printf("局数=%d 白1随机半径=%d seed=%d 执色=%s\n\n",games,r,seed,
		fixedColor=='b'?"A固定执黑":fixedColor=='w'?"A固定执白":"交替");
	fflush(stdout);
	int aw=0,ad=0,al=0;  //A执黑战绩
	int bw=0,bd0=0,bl=0; //A执白战绩(B执黑)
	int bad=0;
	long long plySumB=0,plySumW=0; int plyNB=0,plyNW=0;
	int decoupleSum=0,decoupleN=0,lastHitSum=0;
	chrono::steady_clock::time_point t0=chrono::steady_clock::now();
	for(int g=0;g<games;g++){
		bool aIsBlack = fixedColor=='b'?true : fixedColor=='w'?false : (g%2==0);
		string log;
		int oi=OPENINGS.empty()?-1:(int)((g+seed)%OPENINGS.size());
		int r0=playGame(r,verbose,log,aIsBlack,oi);
		int winner=r0; //1黑 2白
		char tag[8];sprintf(tag,"#%d",g+1);
		const char*res="?";
		if(winner==-1){res="违规";bad++;}
		else if(winner==0){ //和棋(满盘):必须计入分母,否则胜率被系统性高估
			res="和棋";
			if(aIsBlack)ad++; else bd0++;
		}
		else{
			bool blackWin=(winner==1);
			bool aWin=(aIsBlack==blackWin);
			res=aWin?"A胜":"A负";
			if(aIsBlack){if(aWin)aw++;else al++;}
			else{if(aWin)bw++;else bl++;}
		}
		if(r0!=-1){ //违规局不计入步数统计(无意义)
			if(aIsBlack){plySumB+=gLastPlies;plyNB++;}
			else{plySumW+=gLastPlies;plyNW++;}
		}
		printf("%s A执%s -> %s  %d手  %s\n",tag,aIsBlack?"黑":"白",res,gLastPlies,verbose?log.c_str():"");
		fflush(stdout);
	}
	long long el=chrono::duration_cast<chrono::seconds>(chrono::steady_clock::now()-t0).count();
	printf("\n--- 汇总 ---\n");
	printf("A执黑: %d胜 %d和 %d负\n",aw,ad,al);
	printf("A执白: %d胜 %d和 %d负\n",bw,bd0,bl);
	printf("违规局:%d  平均每步%dms 最大单步%dms  总耗时%llds  库命中%d次 反库%d次\n",
		bad,totMoves?totMoveMs/totMoves:0,maxMoveMs,el,bookHits,antiHits);
	printf("平均手数: ");
	if(plyNB)printf("A执黑 %.1f",1.0*plySumB/plyNB);else printf("A执黑 -");
	printf(" | ");
	if(plyNW)printf("A执白 %.1f",1.0*plySumW/plyNW);else printf("A执白 -");
	printf(" | ");
	if(plyNB+plyNW)printf("全部 %.1f",1.0*(plySumB+plySumW)/(plyNB+plyNW));else printf("全部 -");
	printf("\n");
	int tw=aw+bw,tn=aw+ad+al+bw+bd0+bl;
	if(tn){
		double p=1.0*tw/tn,z=1.96;
		double den=1+z*z/tn;
		double c=(p+z*z/(2*tn))/den;
		double hw=z*sqrt(p*(1-p)/tn+z*z/(4.0*tn*tn))/den;
		printf("VCT: 调用%lld次 命中%lld次 总耗时%.1fms\n",gVctCalls,gVctHits,gVctUs/1000.0);
	printf("A总胜率 %.1f%% (%d/%d)  95%%CI [%.1f%%, %.1f%%]\n",
			100*p,tw,tn,100*(c-hw)>0?100*(c-hw):0.0,100*(c+hw)<100?100*(c+hw):100.0);
	printf("耗时A: %lld步 均%.0fms 最大%dms | 耗时B: %lld步 均%.0fms 最大%dms\n",gNstA,gNstA?1.0*gMsA/gNstA:0.0,gMxA,gNstB,gNstB?1.0*gMsB/gNstB:0.0,gMxB);
	}
	if(A.ext)pbStop(EA);
	if(B.ext)pbStop(EB);
return 0;
}

#include<bits/stdc++.h>
using namespace std;
#include"opening.h"
#include"search.h"
#include"vct.h"

int B1=808;          //黑第一手(默认天元)
int timeMs=2000;     //每局面引擎思考时间
int layers=1;        //库层数:1=只到黑2,2=到黑3
string outPath="opening_book.txt";
int minScore=300;    //自验证阈值:低于此值打WARN(如实记录,不静默塞入)
int shard=0,nshard=1;//分片:代表点按序号取模,多进程并行生成后合并(24核机器上快8倍)
//分数分布统计:库的"成色"必须可量化,否则无从判断条目可信度
int nWin=0,nHigh=0,nMid=0,nLow=0,nFail=0;

int mir(int mv,int k){ //8重对称镜像(15路中心8,8)
	int x=mv/100,y=mv%100,N1=N+1;
	if(k==0)return x*100+y;
	if(k==1)return x*100+(N1-y);
	if(k==2)return (N1-x)*100+y;
	if(k==3)return (N1-x)*100+(N1-y);
	if(k==4)return y*100+x;
	if(k==5)return (N1-y)*100+(N1-x);
	if(k==6)return y*100+(N1-x);
	return (N1-y)*100+x;
}
bool isRep(int x,int y){return x<=N+1-x&&y<=N+1-y&&x<=y;} //8重对称代表点

pair<int,int> engineSolve(int tms){ //引擎解当前黑方局面->(着法,分数);searchBest内部已含VCF根层检测
	int sc=0,mv=searchBest(8,3000000,tms,sc);
	//mv==0(无着法)或sc=-INF(连dep=2都没搜完,分数不可信)->标记失败,调用方不得入库
	if(mv==0||sc<-(1<<28)){nFail++;return make_pair(0,sc);}
	if(sc>=999000)nWin++;
	else if(sc>=50000)nHigh++;
	else if(sc>=minScore)nMid++;
	else nLow++;
	return make_pair(mv,sc);
}

//引擎解按8重对称登记入库。w=对方最后一子(调用前须已从盘上撤掉),
//r=(引擎着法,分数)。key=黑走前局面(摆上w的镜像),value=引擎着法的镜像
void bookCur(int w,pair<int,int>r){
	for(int k=0;k<8;k++){
		int wm=mir(w,k),mx=wm/100,my=wm%100;
		if(!legal(mx,my)||bd[mx][my])continue; //镜像点已被占(撞黑1/黑2),跳过该对称
		bd[mx][my]=2;                       //摆上镜像对方子(含k=0原局)
		int mm=mir(r.first,k);
		if(legal(mm/100,mm%100)&&!bd[mm/100][mm%100])OB.add(OB.hashBoard(),mm,r.second);
		bd[mx][my]=0;                       //撤,保持盘面干净
	}
}

int main(int argc,char**argv){
	for(int i=1;i<argc;i++){
		string a=argv[i];
		if(a=="-b1"&&i+1<argc)B1=atoi(argv[++i]);
		else if(a=="-t"&&i+1<argc)timeMs=atoi(argv[++i]);
		else if(a=="-layers"&&i+1<argc)layers=atoi(argv[++i]);
		else if(a=="-o"&&i+1<argc)outPath=argv[++i];
		else if(a=="-minscore"&&i+1<argc)minScore=atoi(argv[++i]);
		else if(a=="-shard"&&i+1<argc)shard=atoi(argv[++i]);
		else if(a=="-nshard"&&i+1<argc)nshard=atoi(argv[++i]);
	}
	OB.initZob();
	clr();
	OB.add(OB.hashBoard(),B1,999000); //空盘->黑1
	printf("gen opening: B1=%d t=%dms layers=%d out=%s\n",B1,timeMs,layers,outPath.c_str());
	fflush(stdout);

	put(B1/100,B1%100); //黑1(put翻pl无妨,hash只看子)
	int cnt=0,total=0,ridx=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(!isRep(x,y)||!legal(x,y))continue;
		int myIdx=ridx++;                      //代表点序号(仅isRep点计数,保证各分片一致)
		if(myIdx%nshard!=shard)continue;        //不属于本分片
		bd[x][y]=2;pl=3-pl;                       //白1(手动放子必须同步翻pl!)
		pair<int,int>r=engineSolve(timeMs);       //引擎解黑2(此时pl=黑)
		if(r.second<minScore)printf("  [WARN] white1=(%d,%d) black2=%d score=%d\n",x,y,r.first,r.second);
		bd[x][y]=0;pl=3-pl;
		if(r.first)bookCur(x*100+y,r);           //8镜像入库(失败局面不入库)
		cnt++;total++;
		if(cnt%4==0){printf("layer1: %d/%d reps, book=%d\n",cnt,36,OB.size());fflush(stdout);OB.save(outPath);}

		if(layers>=2&&r.first){ //第二层:黑2落定后,白2近邻点全展开->黑3
			int b2=r.first;
			bd[x][y]=2;pl=3-pl;                   //白1
			bd[b2/100][b2%100]=1;pl=3-pl;          //黑2(pl回黑)
			int c2=0;
			for(int u=1;u<=N;u++)for(int v=1;v<=N;v++){
				if(!legal(u,v))continue;
				//邻近剪枝:离任何已有子<=2(实战白2不会下远处)
				bool near=0;
				for(int a=-2;a<=2&&!near;a++)for(int b=-2;b<=2;b++){
					int p=u+a,q=v+b;
					if(p<1||p>N||q<1||q>N)continue;
					if(bd[p][q]){near=1;break;}
				}
				if(!near)continue;
				bd[u][v]=2;pl=3-pl;                //白2
				pair<int,int>r2=engineSolve(timeMs);//引擎解黑3(此时pl=黑)
				if(r2.second<minScore)printf("  [WARN] w1=(%d,%d) w2=(%d,%d) black3=%d score=%d\n",x,y,u,v,r2.first,r2.second);
				bd[u][v]=0;pl=3-pl;
				if(r2.first)bookCur(u*100+v,r2);   //白2已撤,函数内自摆其镜像
				c2++;total++;
			}
			bd[b2/100][b2%100]=0;pl=3-pl;          //撤黑2
			bd[x][y]=0;pl=3-pl;                    //撤白1
			printf("layer2 rep(%d,%d): %d white2 pts, book=%d\n",x,y,c2,OB.size());
			fflush(stdout);
			OB.save(outPath);
		}
	}
	OB.save(outPath);
	printf("DONE. positions solved=%d book=%d -> %s\n",total,OB.size(),outPath.c_str());
	printf("分数分布: 必胜(>=999000)=%d 大优(>=50000)=%d 中(>=%d)=%d 低=%d 失败=%d\n",
		nWin,nHigh,minScore,nMid,nLow,nFail);
	printf("必胜占比 %.1f%%\n",total?100.0*nWin/total:0.0);
	return 0;
}

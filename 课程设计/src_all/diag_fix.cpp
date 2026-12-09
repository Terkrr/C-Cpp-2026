//diag_fix.cpp - compare evaluation formulas on the sparse screenshot position.
//ASCII-only comments: this project's sources are GBK encoded.
//Build: g++ -O2 -std=c++11 -finput-charset=GBK -Isrc_all src_all/board.cpp src_all/threat.cpp src_all/eval.cpp src_all/diag_fix.cpp -o diag_fix.exe
#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"eval.h"
struct Row{int x,y,dist;long long d;};
static const int DX[4]={1,0,1,1};
static const int DY[4]={0,1,1,-1};
static int nearAny(int x,int y){
	int best=99;
	for(int a=1;a<=N;a++)for(int b=1;b<=N;b++)
		if(bd[a][b])best=min(best,max(abs(a-x),abs(b-y)));
	return best;
}
static int linkCount(int c){
	int n=0;
	for(int a=1;a<=N;a++)for(int b=1;b<=N;b++)if(bd[a][b]==c){
		for(int d=0;d<4;d++){
			int nx=a+DX[d],ny=b+DY[d];
			if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny]==c)n++;
		}
	}
	return n;
}
//Rapfi-style: score REAL stones by their 4-direction pattern combination.
//Lookup weights are non-linear: one open three beats thirty open twos.
static const int SW[7]={300000,90000,15000,12000,600,150,0};
static int shapeVal(int x,int y,int c){
	int t[4];for(int d=0;d<4;d++)t[d]=typeDir(x,y,d,c);
	sort(t,t+4);
	int v=0,n3=0,n4=0;
	for(int d=0;d<4;d++){
		v+=SW[t[d]];
		if(t[d]<=T_O3)n3++;
		if(t[d]<=T_F4)n4++;
	}
	if(n3>=2)v+=80000;  //double-three combo
	if(n4>=2)v+=200000; //double-four combo
	return v;
}
static long long shapeScore(){
	long long s=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y]==1)s+=shapeVal(x,y,1);
		else if(bd[x][y]==2)s-=shapeVal(x,y,2);
	}
	return s;
}
//score = black minus white, mode 0..7
static long long score(int mode){
	bool act[25][25];memset(act,0,sizeof(act));
	if(mode==5){
		for(int a=1;a<=N;a++)for(int b=1;b<=N;b++)if(bd[a][b])
			for(int d=0;d<4;d++)for(int s=1;s<=4;s++){
				int nx=a+DX[d]*s,ny=b+DY[d]*s;
				if(nx<1||nx>N||ny<1||ny>N||bd[nx][ny])break;
				act[nx][ny]=true;
			}
	}
	long long s=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int kb=classifyPointPub(x,y,1),kw=classifyPointPub(x,y,2);
		long long vb=kb<9?gW[kb]:0,vw=kw<9?gW[kw]:0;
		int d=nearAny(x,y);
		if(mode==1){
			if(kb>=7)vb/=5;
			if(kw>=7)vw/=5;
		}else if(mode==2){
			if(d>2){vb=0;vw=0;}
		}else if(mode==3){
			if(d>2){vb=0;vw=0;}
			if(kb>=7)vb/=5;
			if(kw>=7)vw/=5;
		}else if(mode==4){
			if(d>2){vb=0;vw=0;}
		}else if(mode==5){
			if(kb>=7&&!act[x][y])vb=0;
			if(kw>=7&&!act[x][y])vw=0;
		}
		s+=vb-vw;
	}
	if(mode==4)s+=300LL*(linkCount(1)-linkCount(2));
	if(mode==6)return shapeScore();
	if(mode==7)return shapeScore()+s/3;
	return s;
}
static void setup(){
	clr();
	//screenshot 0-based: black (7,7)(7,10), white (6,6)(7,8); engine is 1-based
	bd[8][8]=1;bd[8][11]=1;bd[7][7]=2;bd[8][9]=2;
	syncBBox();
}
int main(){
	const char*NM[6]={"0 current","1 low/5","2 local r2","3 local+low/5","4 local+link","5 direction-dedup"};
	for(int mode=0;mode<6;mode++){
		setup();
		long long base=score(mode);
		vector<Row>rs;
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			if(bd[x][y])continue;
			int dist=nearAny(x,y);
			bd[x][y]=1;
			long long d=score(mode)-base;
			bd[x][y]=0;
			rs.push_back({x,y,dist,d});
		}
		sort(rs.begin(),rs.end(),[](const Row&a,const Row&b){return a.d>b.d;});
		int bestAdj=999,rankFar=999;long long top=rs[0].d,tenth=rs[9].d;
		for(int i=0;i<(int)rs.size();i++){
			if(rs[i].dist<=1&&bestAdj==999)bestAdj=i+1;
			if(rs[i].x==11&&rs[i].y==11)rankFar=i+1;
		}
		printf("\n=== %s === base=%lld\n",NM[mode],base);
		printf("top8:");
		for(int i=0;i<8;i++)printf(" (%d,%d)%lld",rs[i].x-1,rs[i].y-1,rs[i].d);
		printf("\n  best-adjacent-rank=%d  (10,10)-rank=%d  top1=%lld top10th=%lld spread=%.1f%%\n",
			bestAdj,rankFar,top,tenth,top?100.0*(top-tenth)/abs(top):0.0);
	}
	return 0;
}

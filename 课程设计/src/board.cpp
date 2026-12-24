#include<bits/stdc++.h>
#include"board.h"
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

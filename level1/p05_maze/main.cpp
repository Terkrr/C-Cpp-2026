#include<bits/stdc++.h>
#include<windows.h>
#include<conio.h>
using namespace std;
char maze[20][20];
int playerX=1,playerY=1;
int DX[4]={-1,1,0,0},DY[4]={0,0,-1,1};
bool won=false;
HANDLE hOut;
inline void setCursorVisible(bool visible){
	CONSOLE_CURSOR_INFO cursor_info={1,visible?1:0};
	SetConsoleCursorInfo(hOut,&cursor_info);
}
//完全随机再判连通复杂度爆炸 先生成一条合法路径 随便打点墙保证能玩
inline void dfs(int x,int y){
	maze[x][y]=' ';
	int dirs[4]={0,1,2,3};
	for(int i=4;i>1;i--) swap(dirs[i-1],dirs[rand()%i]);//Fisher-Yates
	for(int i=0;i<4;i++){
		int d=dirs[i];
		int nx=x+DX[d]*2, ny=y+DY[d]*2;
		if(nx>0&&nx<15&&ny>0&&ny<15&&maze[nx][ny]=='#'){
			maze[x+DX[d]][y+DY[d]]=' ';
			dfs(nx,ny);
		}
	}
}
//避免枯燥采用了随机地图生成
inline void init(){
	memset(maze,'#',sizeof(maze));
	dfs(1,1);
	for(int i=1;i<=25;i++) maze[rand()%13+2][rand()%13+2]=' ';
	maze[13][13]='E';
	playerX=1,playerY=1;
	maze[playerX][playerY]='P';
}
inline void put(){
	SetConsoleCursorPosition(hOut,{0,0});//光标直接回左上角 不用system cls
	for(int i=1;i<=15;i++){
		for(int j=1;j<=15;j++) cout<<maze[i][j];
		cout<<"  \n";
	}
	cout<<"方向键/WASD移动  Q退出    \n";
	cout.flush();
}
inline void move(int mx,int my){
	if(won) return;
	int nx=playerX+mx,ny=playerY+my;
	if(nx<1||nx>15||ny<1||ny>15) return;
	if(maze[nx][ny]=='#') return;
	maze[playerX][playerY]=' ';
	playerX=nx,playerY=ny;
	if(maze[nx][ny]=='E'){
		maze[playerX][playerY]='P';
		won=true;
		put();
		cout<<"\n     强强强!!! 到达出口,赢得游戏!\n";
		return;
	}
	maze[playerX][playerY]='P';
	put();
}
int main(){
	srand((unsigned)time(0));
	hOut=GetStdHandle(STD_OUTPUT_HANDLE);
	setCursorVisible(false);
	init();
	put();
	while(!won){
		//同时支持上下左右和WASD操作模式
		if(_kbhit()){
			int ch=_getch();
			if(ch==0||ch==224){
				ch=_getch();
				if(ch==72) move(-1,0);
				else if(ch==80) move(1,0);
				else if(ch==75) move(0,-1);
				else if(ch==77) move(0,1);
			}
			else if(ch=='w'||ch=='W') move(-1,0);
			else if(ch=='s'||ch=='S') move(1,0);
			else if(ch=='a'||ch=='A') move(0,-1);
			else if(ch=='d'||ch=='D') move(0,1);
			//Q退出
			else if(ch=='q'||ch=='Q') break;
		}else Sleep(10);
	}
	if(won) _getch();
	setCursorVisible(true);
	return 0;
}

#include<bits/stdc++.h>
#include<windows.h>
#include<conio.h>
using namespace std;

//15x15  #墙 空格地板 X目标 O箱子 *箱子在目标上 P玩家 +玩家在目标上
const int N=15;
char maze[20][20];
int playerX,playerY;
int boxesLeft;
int steps,curLevel;
int bestSteps[1005];
int DX[4]={-1,1,0,0},DY[4]={0,0,-1,1};
HANDLE hOut;
inline void setCursorVisible(bool visible){
	CONSOLE_CURSOR_INFO cursor_info={1,visible?1:0};
	SetConsoleCursorInfo(hOut,&cursor_info);
}
inline bool inside(int x,int y){
	return x>=1&&x<=N&&y>=1&&y<=N;
}
//成绩每行: 关卡 最少步数
inline void loadScore(){
	ifstream fin("score.txt");
	if(!fin) return;
	int lv,best;
	while(fin>>lv>>best){
		if(lv>=1&&lv<=999&&best>0) bestSteps[lv]=best;
	}
	fin.close();
}
inline void updateScore(){
	if(bestSteps[curLevel]==0||steps<bestSteps[curLevel]){
		bestSteps[curLevel]=steps;
		cout<<"\n恭喜破纪录!!!\n";
	}
	ofstream fout("score.txt");
	if(!fout){ cout<<"成绩文件保存失败\n"; return; }
	for(int i=1;i<=999;i++){
		if(bestSteps[i]!=0) fout<<i<<" "<<bestSteps[i]<<'\n';
	}
	fout.close();
}
//先找当前目录 找不到再往上翻一级
inline bool loadMap(int lv){
	string dirs[3]={"","level1/p06_push_boxes/","../"};
	ifstream fin;
	for(int t=0;t<3;t++){
		fin.clear();
		fin.open((dirs[t]+"map"+to_string(lv)+".txt").c_str());
		if(fin) break;
	}
	if(!fin) return false;
	memset(maze,' ',sizeof(maze));
	playerX=playerY=0;
	boxesLeft=0;
	string line;
	int row=0;
	while(getline(fin,line)&&row<N){
		if(!line.empty()&&line[line.size()-1]=='\r') line.erase(line.size()-1);
		row++;
		for(int j=0;j<(int)line.size()&&j<N;j++){
			char c=line[j];
			if(c=='.') c=' ';
			maze[row][j+1]=c;
		}
	}
	fin.close();
	if(row!=N) return false;
	int boxes=0,targets=0;
	for(int i=1;i<=N;i++){
		for(int j=1;j<=N;j++){
			char c=maze[i][j];
			if(c=='P'){
				if(playerX) return false;
				playerX=i,playerY=j;
			}
			else if(c=='O') boxes++,boxesLeft++;
			else if(c=='*') boxes++;
			else if(c=='X') targets++;
			else if(c!=' '&&c!='#') return false;
		}
	}
	if(!playerX||boxes==0||boxes!=targets) return false;
	return true;
}
//光标回左上角直接覆写 不闪屏
inline void put(){
	COORD pos={0,0};
	SetConsoleCursorPosition(hOut,pos);
	cout<<"关卡:"<<curLevel<<"  步数:"<<steps<<"  剩余箱子:"<<boxesLeft<<"      \n";
	for(int i=1;i<=N;i++){
		for(int j=1;j<=N;j++) cout<<maze[i][j];
		cout<<" \n";
	}
	cout<<"方向键/WASD移动  R重开本关  Q退出        \n";
	cout.flush();
}
//推箱子
inline void move(int mx,int my){
	int nx=playerX+mx,ny=playerY+my;
	if(!inside(nx,ny)||maze[nx][ny]=='#') return;
	if(maze[nx][ny]=='O'||maze[nx][ny]=='*'){
		int bx=nx+mx,by=ny+my;
		if(!inside(bx,by)) return;
		if(maze[bx][by]=='#'||maze[bx][by]=='O'||maze[bx][by]=='*') return;
		bool onTarget=(maze[nx][ny]=='*');
		maze[nx][ny]=onTarget?'X':' ';
		if(maze[bx][by]=='X'){
			maze[bx][by]='*';
			if(!onTarget) boxesLeft--;
		}else{
			maze[bx][by]='O';
			if(onTarget) boxesLeft++;
		}
	}
	maze[playerX][playerY]=(maze[playerX][playerY]=='+')?'X':' ';
	playerX=nx,playerY=ny;
	maze[playerX][playerY]=(maze[playerX][playerY]=='X')?'+':'P';
	steps++;
}
int main(){
	hOut=GetStdHandle(STD_OUTPUT_HANDLE);
	setCursorVisible(false);
	loadScore();
	while(true){
		cout<<"请输入您想要玩第几张地图(1-3, 输入0退出): ";
		if(!(cin>>curLevel)){ cout<<"\n"; setCursorVisible(true); return 0; }
		if(curLevel==0){ setCursorVisible(true); return 0; }
		if(curLevel<1||curLevel>999){ cout<<"没有这张地图\n"; continue; }
		if(loadMap(curLevel)) break;
		cout<<"地图"<<curLevel<<"不存在或格式有误,请重新选择\n";
	}
	steps=0;
	put();
	while(true){
		if(_kbhit()){
			int ch=_getch();
			bool acted=true;
			if(ch==0||ch==224){
				ch=_getch();
				if(ch==72) move(-1,0);
				else if(ch==80) move(1,0);
				else if(ch==75) move(0,-1);
				else if(ch==77) move(0,1);
				else acted=false;
			}
			else if(ch=='w'||ch=='W') move(-1,0);
			else if(ch=='s'||ch=='S') move(1,0);
			else if(ch=='a'||ch=='A') move(0,-1);
			else if(ch=='d'||ch=='D') move(0,1);
			//R重开本关 Q退出
			else if(ch=='r'||ch=='R'){ loadMap(curLevel); steps=0; }
			else if(ch=='q'||ch=='Q') break;
			else acted=false;
			if(!acted) continue;
			put();
			if(boxesLeft==0){
				cout<<"\n强强强!!! 恭喜过关!\n";
				cout<<"本次共用步数："<<steps<<"步\n";
				updateScore();
				cout<<"按任意键结束...\n";
				_getch();
				break;
			}
		}else Sleep(10);
	}
	setCursorVisible(true);
	return 0;
}

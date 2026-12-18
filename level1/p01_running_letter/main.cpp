#include<bits/stdc++.h>
#include<windows.h>
#include<conio.h>
using namespace std;

//用了关闭光标和查询显示屏宽度函数来符合任务要求
inline void setCursorVisible(bool visible){
	CONSOLE_CURSOR_INFO cursor_info={1,visible?1:0};
	SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE),&cursor_info);
}
inline int getConsoleWidth(){
	CONSOLE_SCREEN_BUFFER_INFO csbi;

	if(!GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE),&csbi)) return 80;
	int w=csbi.srWindow.Right-csbi.srWindow.Left+1;
	return w<2?2:w;
}
int main(){
	setCursorVisible(false);
	//cnt是前面空格数 f=0往右 f=1往左
	int cnt=0,f=0;
	int lastLen=0;
	//按任意键退出
	while(!_kbhit()){
		//取不到窗口宽度就按80算
		int N=getConsoleWidth()-1;
		if(cnt>N) cnt=N,f=1;
		string line;
		line.append(cnt,' ');
		line+='a';
		int pad=max(0,min(lastLen,N+1)-(int)line.size());
		line.append(pad,' ');
		lastLen=line.size();
		//回到行首重画 比cls闪屏好多了
		cout<<'\r'<<line<<flush;
		Sleep(50);
		if(!f){
			cnt++;
			if(cnt>=N){ cnt=N; f=1; }
		}else{
			cnt--;
			if(cnt<=0){ cnt=0; f=0; }
		}
	}
	_getch();
	setCursorVisible(true);
	cout<<'\n';
	return 0;
}

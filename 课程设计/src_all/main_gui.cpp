//无禁手五子棋 AI —— Windows GDI 图形界面(单文件, 不依赖 EasyX, 用 Dev-C++ 自带 windows.h)
//启动后先出菜单: 选思考强度 -> 点"执黑/执白"即开局。
//也支持命令行跳过菜单直接开局: gomoku_gui.exe [-t 毫秒] [-d 深度] [-w 人执黑]
//对局中: R=回到菜单重选   Q=退出
//AI 在后台线程思考, 用 PostMessage 通知主线程落子
//注: 界面固定文字一律宽字符 + TextOutW(源码GBK,编译须带-finput-charset=GBK,不用ANSI API)
#include<bits/stdc++.h>
#ifndef UNICODE
#define UNICODE          //让通用 API 一律走 W 版, 否则 CreateWindowW/SetWindowTextW 会被宏重定向到 A 版
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include<windows.h>
using namespace std;
#include"board.h"
#include"search.h"
#include"eval.h"
#include"opening.h"

//==========界面常量==========
const int CELL=36,MARG=36;                 //格距/边距
const int WD=MARG*2+CELL*(N-1)+230;        //窗口宽(棋盘+右侧信息栏)
const int HG=MARG*2+CELL*(N-1)+40;         //窗口高
int timeMs=3000,dep=10,humanColor=2;       //思考毫秒/深度/人执子(2=白,1=黑)
int lastMv=0;                              //最后一手(编码 x*100+y)
bool aiThinking=0;                         //AI线程是否在跑
//2026-11-02 显示快照: AI 线程搜索时会在全局 bd 上反复落子/撤销(推演变化),
//界面若直接读 bd, 重绘就会把正在推演的临时棋子画出来 -> 用户看到"幻象棋子一闪而过"。
//绘制一律读这份快照, 只在"确认落子"时同步一次。
int disp[25][25];
void syncDisp(){for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)disp[x][y]=bd[x][y];}
//2026-11-02 悔棋: 只记坐标, 撤子时按 bd/pl 回退。开局库 query 每次按盘面重算 hash,
//所以直接改 bd 不会污染库查询; 搜索入口也会 syncBBox, 不会残留脏包围框。
vector<pair<int,int> > hist;
int lastScore=0;long long lastNodes=0;bool lastBook=0;
char stLine[256]="";                       //状态行(纯ASCII)
HWND g_hw=NULL;
bool obLoaded=0;                           //OB在opening.cpp里(gui直接用)

//==========菜单状态==========
#define ST_MENU 0
#define ST_PLAY 1
int gState=ST_MENU;                        //0=选单 1=对局
int gLevel=1;                              //0快 1标准 2强
int gAgg=0;                                //0标准 1进攻(默认关,仅供娱乐)
int gGen=0;                                //对局代号: 旧线程回传的着法按此作废
const int LVT[3]={800,3000,8000};          //三档思考时间
HFONT gFont=NULL;

//菜单按钮矩形
const RECT RC_BLACK={200,200,390,265};
const RECT RC_WHITE={416,200,606,265};
const RECT RC_LV[3]={{118,340,293,390},{316,340,491,390},{514,340,689,390}};
const RECT RC_STYLE[2]={{200,432,390,482},{416,432,606,482}};

int b2sx(int y){return MARG+(y-1)*CELL;}   //列号->屏幕x
int b2sy(int x){return MARG+(x-1)*CELL;}   //行号->屏幕y
int s2bx(int px){int v=(px-MARG+CELL/2)/CELL+1;return v>=1&&v<=N?v:0;}
int s2by(int py){int v=(py-MARG+CELL/2)/CELL+1;return v>=1&&v<=N?v:0;}
void tw(HDC hdc,int x,int y,const wchar_t*s){TextOutW(hdc,x,y,s,wcslen(s));} //宽字符输出

HFONT uiFont(){                             //统一字体(默认System位图字体显示不了中文)
	if(!gFont)gFont=CreateFontW(-18,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
		OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei");
	return gFont;
}
bool hit(const RECT&r,int x,int y){return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}

void btn(HDC hdc,const RECT&r,const wchar_t*t,bool active){
	HBRUSH b=CreateSolidBrush(active?RGB(232,178,90):RGB(250,244,232));
	HBRUSH ob=(HBRUSH)SelectObject(hdc,b);
	HPEN p=CreatePen(PS_SOLID,2,active?RGB(160,100,30):RGB(150,140,120));
	HPEN op=(HPEN)SelectObject(hdc,p);
	Rectangle(hdc,r.left,r.top,r.right,r.bottom);
	SelectObject(hdc,ob);SelectObject(hdc,op);DeleteObject(b);DeleteObject(p);
	SetTextColor(hdc,RGB(40,30,20));
	SIZE sz;GetTextExtentPoint32W(hdc,t,wcslen(t),&sz);
	TextOutW(hdc,(r.left+r.right-sz.cx)/2,(r.top+r.bottom-sz.cy)/2,t,wcslen(t));
}

//==========选单画面==========
void drawMenu(HDC hdc){
	RECT rc;GetClientRect(g_hw,&rc);
	FillRect(hdc,&rc,(HBRUSH)GetStockObject(WHITE_BRUSH));
	SetBkMode(hdc,TRANSPARENT);
	SetTextColor(hdc,RGB(40,30,20));
	{
		const wchar_t*t=L"无禁手五子棋 AI";
		SIZE sz;GetTextExtentPoint32W(hdc,t,wcslen(t),&sz);
		TextOutW(hdc,(rc.right-sz.cx)/2,90,t,wcslen(t));
	}
	{
		const wchar_t*t=L"先点下面选思考强度，再点执子开始对局";
		SIZE sz;GetTextExtentPoint32W(hdc,t,wcslen(t),&sz);
		SetTextColor(hdc,RGB(110,100,85));
		TextOutW(hdc,(rc.right-sz.cx)/2,128,t,wcslen(t));
	}
	btn(hdc,RC_BLACK,L"执黑 · 先手",false);
	btn(hdc,RC_WHITE,L"执白 · 后手",false);
	{
		const wchar_t*t=L"思考强度";
		SIZE sz;GetTextExtentPoint32W(hdc,t,wcslen(t),&sz);
		SetTextColor(hdc,RGB(110,100,85));
		TextOutW(hdc,(rc.right-sz.cx)/2,312,t,wcslen(t));
	}
	btn(hdc,RC_LV[0],L"快速 0.8s",gLevel==0);
	btn(hdc,RC_LV[1],L"标准 3s",gLevel==1);
	btn(hdc,RC_LV[2],L"强力 8s",gLevel==2);
	{
		const wchar_t*t=L"AI 风格(进攻模式会减弱防守,仅供娱乐)";
		SIZE sz;GetTextExtentPoint32W(hdc,t,wcslen(t),&sz);
		SetTextColor(hdc,RGB(110,100,85));
		TextOutW(hdc,(rc.right-sz.cx)/2,408,t,wcslen(t));
	}
	btn(hdc,RC_STYLE[0],L"标准 · 均衡",gAgg==0);
	btn(hdc,RC_STYLE[1],L"进攻 · 抢先",gAgg==1);
	{
		const wchar_t*t=L"对局中按 R 可回到本页重选，Q 退出";
		SIZE sz;GetTextExtentPoint32W(hdc,t,wcslen(t),&sz);
		SetTextColor(hdc,RGB(150,140,125));
		TextOutW(hdc,(rc.right-sz.cx)/2,525,t,wcslen(t));
	}
}

//==========棋盘画面==========
void drawBoard(HDC hdc){
	RECT rc;GetClientRect(g_hw,&rc);
	FillRect(hdc,&rc,(HBRUSH)GetStockObject(WHITE_BRUSH));
	//棋盘木色底
	HBRUSH wood=CreateSolidBrush(RGB(222,184,135));
	RECT br={MARG-18,MARG-18,MARG+(N-1)*CELL+18,MARG+(N-1)*CELL+18};
	FillRect(hdc,&br,wood);DeleteObject(wood);
	//网格线
	HPEN gp=CreatePen(PS_SOLID,1,RGB(60,60,60));
	HPEN op=(HPEN)SelectObject(hdc,gp);
	for(int i=1;i<=N;i++){
		MoveToEx(hdc,b2sx(1),b2sy(i),NULL);LineTo(hdc,b2sx(N),b2sy(i));
		MoveToEx(hdc,b2sx(i),b2sy(1),NULL);LineTo(hdc,b2sx(i),b2sy(N));
	}
	//星位
	int star[5][2]={{4,4},{4,12},{12,4},{12,12},{8,8}};
	for(int i=0;i<5;i++){
		int sx=b2sx(star[i][1]),sy=b2sy(star[i][0]);
		Ellipse(hdc,sx-4,sy-4,sx+4,sy+4);
	}
	//棋子
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(!disp[x][y])continue;
		int sx=b2sx(y),sy=b2sy(x),r=CELL/2-3;
		HBRUSH b=CreateSolidBrush(disp[x][y]==1?RGB(20,20,20):RGB(245,245,245));
		HBRUSH ob=(HBRUSH)SelectObject(hdc,b);
		HPEN ep=CreatePen(PS_SOLID,1,RGB(80,80,80));
		HPEN oep=(HPEN)SelectObject(hdc,ep);
		Ellipse(hdc,sx-r,sy-r,sx+r,sy+r);
		SelectObject(hdc,ob);SelectObject(hdc,oep);
		DeleteObject(b);DeleteObject(ep);
	}
	//最后一手红圈
	if(lastMv){
		int sx=b2sx(lastMv%100),sy=b2sy(lastMv/100);
		HPEN rp=CreatePen(PS_SOLID,2,RGB(220,30,30));
		HPEN orp=(HPEN)SelectObject(hdc,rp);
		Ellipse(hdc,sx-7,sy-7,sx+7,sy+7);
		SelectObject(hdc,orp);DeleteObject(rp);
	}
	SelectObject(hdc,op);DeleteObject(gp);
	//右侧信息栏
	int ix=MARG+(N-1)*CELL+34;
	SetBkMode(hdc,TRANSPARENT);
	SetTextColor(hdc,RGB(40,30,20));
	tw(hdc,ix,20,L"无禁手五子棋 AI");
	SetTextColor(hdc,RGB(110,100,85));
	tw(hdc,ix,46,L"规则:无禁手 长连算胜");
	{
		wchar_t b2[128];
		wsprintfW(b2,L"你执:%s   AI执:%s",humanColor==1?L"黑(X)":L"白(O)",humanColor==1?L"白(O)":L"黑(X)");
		tw(hdc,ix,72,b2);
	}
	{
		wchar_t b2[128];
		wsprintfW(b2,L"思考:%dms/步",timeMs);
		tw(hdc,ix,98,b2);
	}
	tw(hdc,ix,124,obLoaded?L"开局库:已加载":L"开局库:未加载");
	tw(hdc,ix,150,gAgg?L"风格:进攻(防守减弱)":L"风格:标准");
	if(aiThinking)tw(hdc,ix,182,L"AI 思考中...");
	else if(lastMv){
		char buf[256];
		sprintf(buf,"last move: %d,%d",lastMv/100,lastMv%100);
		TextOutA(hdc,ix,182,buf,strlen(buf));
	}
	if(stLine[0])TextOutA(hdc,ix,238,stLine,strlen(stLine));
	SetTextColor(hdc,RGB(150,140,125));
	tw(hdc,ix,400,L"点击落子");
	tw(hdc,ix,426,L"U=悔棋  R=重开  Q=退出");
}

void drawAll(HWND hw){
	PAINTSTRUCT ps;HDC hdc=BeginPaint(hw,&ps);
	HFONT of=(HFONT)SelectObject(hdc,uiFont());
	if(gState==ST_MENU)drawMenu(hdc);else drawBoard(hdc);
	SelectObject(hdc,of);
	EndPaint(hw,&ps);
}

//==========开始新局==========
void startGame(int human){
	gGen++;                                  //代号+1: 上一局还在跑的线程回传的着法将被丢弃
	evSetAggMode(gAgg);                      //2026-11-05:菜单所选风格落地到评估系数
	humanColor=human;
	clr();lastMv=0;lastScore=0;lastNodes=0;lastBook=0;stLine[0]=0;
	if(human==2){put(8,8);lastMv=808;}       //人执白: AI执黑先下天元
	syncDisp();                              //棋局初态写入快照
	hist.clear();                            //新局: 清空悔棋历史
	gState=ST_PLAY;
	InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
}

//==========AI线程==========
#define WM_AIMOVE (WM_USER+1)
DWORD WINAPI aiThread(LPVOID pv){ //后台思考,只算着法不碰界面
	int gen=(int)(size_t)pv;
	int c=pl;
	int sc=0,mv=0;
	//开局库:黑方走前查询
	if(c==1&&obLoaded){
		int bsc;int bmv=OB.query(bsc);
		if(bmv&&legal(bmv/100,bmv%100)){mv=bmv;sc=bsc;lastBook=1;}
	}
	if(!mv){mv=searchBest(dep,3000000,timeMs,sc);lastBook=0;}
	lastScore=sc;lastNodes=sNodes;
	if(!mv)mv=(N/2+1)*100+(N/2+1);
	PostMessage(g_hw,WM_AIMOVE,(WPARAM)mv,(LPARAM)gen);
	return 0;
}
void startAI(){
	if(aiThinking)return;
	syncDisp();                              //线程启动前锁存真实局面
	aiThinking=1;InvalidateRect(g_hw,NULL,0);
	CreateThread(NULL,0,aiThread,(LPVOID)(size_t)gGen,0,NULL);
}

//==========悔棋==========
//撤一手: 清格子 + 行棋方翻回 + 重算包围框 + 刷新显示快照
bool undoOne(){
	if(hist.empty())return false;
	pair<int,int> m=hist.back();hist.pop_back();
	bd[m.first][m.second]=0;
	pl=3-pl;
	syncBBox();
	lastMv=hist.empty()?0:hist.back().first*100+hist.back().second;
	lastScore=0;lastNodes=0;lastBook=0;stLine[0]=0;
	syncDisp();
	return true;
}
//悔一手(=撤掉 AI 的应手 + 我的那手), 撤到我方该走为止。撤不动就不撤。
void undoMove(){
	if(aiThinking)return;                       //思考中禁止, 否则线程会往撤过的盘面里写
	if(hist.empty())return;
	int steps=0,p=pl;
	while(steps<2&&steps<(int)hist.size()){
		p=3-p;steps++;
		if(p==humanColor)break;
	}
	if(p!=humanColor)return;                    //比如人执白只剩天元那手, 撤了会轮到黑方卡住
	for(int i=0;i<steps;i++)undoOne();
	InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
}

//==========窗口过程==========
LRESULT CALLBACK wndProc(HWND hw,UINT msg,WPARAM wp,LPARAM lp){
	switch(msg){
	case WM_PAINT:drawAll(hw);return 0;
	case WM_LBUTTONDOWN:{
		int px=LOWORD(lp),py=HIWORD(lp);
		if(gState==ST_MENU){
			for(int i=0;i<3;i++)if(hit(RC_LV[i],px,py)){gLevel=i;timeMs=LVT[i];break;}
			if(hit(RC_STYLE[0],px,py)){gAgg=0;evSetAggMode(0);InvalidateRect(hw,NULL,0);break;}
			if(hit(RC_STYLE[1],px,py)){gAgg=1;evSetAggMode(1);InvalidateRect(hw,NULL,0);break;}
			InvalidateRect(hw,NULL,0);
			if(hit(RC_BLACK,px,py)){startGame(1);break;}
			if(hit(RC_WHITE,px,py)){startGame(2);break;}
			break;
		}
		int x=s2by(HIWORD(lp)),y=s2bx(LOWORD(lp)); //行号取自纵像素(HIWORD), 列号取自横像素(LOWORD)
		if(aiThinking||pl!=humanColor||!legal(x,y))break; //2026-11-02 aiThinking 先判: 思考期间 bd 正被搜索线程改, 不该读
		put(x,y);lastMv=x*100+y;syncDisp();hist.push_back(make_pair(x,y));
		InvalidateRect(hw,NULL,0);UpdateWindow(hw);
		if(win(x,y)){sprintf(stLine,"You win! (5 in a row)");InvalidateRect(hw,NULL,0);break;}
		startAI();
		break;
	}
	case WM_AIMOVE:{
		if((int)lp!=gGen)break;              //上一局遗留的线程, 丢弃
		int mv=(int)wp;
		aiThinking=0;
		if(mv>0&&legal(mv/100,mv%100)){
			put(mv/100,mv%100);lastMv=mv;syncDisp();hist.push_back(make_pair(mv/100,mv%100));
			if(win(mv/100,mv%100))sprintf(stLine,"AI wins! (5 in a row)");
			else stLine[0]=0;
		}
		InvalidateRect(hw,NULL,0);UpdateWindow(hw);
		break;
	}
	case WM_CHAR:
		if(wp=='q'||wp=='Q')PostQuitMessage(0);
		else if((wp=='u'||wp=='U')&&!aiThinking)undoMove();
		else if((wp=='r'||wp=='R')&&!aiThinking){gState=ST_MENU;InvalidateRect(hw,NULL,0);}
		break;
	case WM_DESTROY:PostQuitMessage(0);return 0;
	}
	return DefWindowProc(hw,msg,wp,lp);
}

//==========入口==========
int WINAPI WinMain(HINSTANCE hInst,HINSTANCE,PSTR,int sw){
	bool cmdMode=false;
	const char*m0=getenv("MODE");
	if(m0&&(strcmp(m0,"AGG")==0||atoi(m0)==1))gAgg=1;
	{ //命令行: -t 毫秒 -d 深度 -w(人执黑) -> 跳过菜单直接开局
		char*a=GetCommandLineA();
		vector<string> tk;string cur;
		for(char*p=a;*p;p++){if(*p==' '){if(!cur.empty())tk.push_back(cur);cur.clear();}else cur+=*p;}
		if(!cur.empty())tk.push_back(cur);
		for(int i=1;i<(int)tk.size();i++){
			if(tk[i]=="-t"&&i+1<(int)tk.size()){timeMs=atoi(tk[++i].c_str());cmdMode=true;}
			else if(tk[i]=="-d"&&i+1<(int)tk.size()){dep=atoi(tk[++i].c_str());cmdMode=true;}
			else if(tk[i]=="-w"){humanColor=1;cmdMode=true;}
			else if(tk[i]=="-a"){gAgg=1;cmdMode=true;}   //命令行直接开进攻模式
		}
	}
	//加载开局库: RenLib 官方黑必胜定式优先, 连珠全开局树补充
	OB.initZob();
	if(OB.loadSequences("../books/renlib/renlib_black.txt"))obLoaded=1;
	OB.loadSequences("../books/renlib/renlib_all.txt",true);
	//注册窗口类
	WNDCLASSEXW wc={sizeof(WNDCLASSEXW)};
	wc.lpfnWndProc=wndProc;wc.hInstance=hInst;wc.lpszClassName=L"GomokuWnd";
	wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hbrBackground=(HBRUSH)GetStockObject(WHITE_BRUSH);
	RegisterClassExW(&wc);
	g_hw=CreateWindowW(L"GomokuWnd",L"五子棋 AI(无禁手 · VCF/VCT)",
		WS_OVERLAPPEDWINDOW^WS_THICKFRAME^WS_MAXIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,WD,HG,
		NULL,NULL,hInst,NULL);
	ShowWindow(g_hw,sw);UpdateWindow(g_hw);
	clr();
	evSetAggMode(gAgg);
	if(cmdMode){                             //命令行给了参数: 直接开局, 不走菜单
		gState=ST_PLAY;
		if(humanColor==2){put(8,8);lastMv=808;}
	}else{                                   //默认: 进菜单等人选
		gState=ST_MENU;timeMs=LVT[gLevel];
	}
	InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
	MSG m;
	while(GetMessage(&m,NULL,0,0)){TranslateMessage(&m);DispatchMessage(&m);}
	return 0;
}

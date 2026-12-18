//无禁手五子棋 AI —— Windows GDI 图形界面(单文件, 不依赖 EasyX, 用 Dev-C++ 自带 windows.h)
//启动后先出菜单: 选思考强度 -> 点"执黑/执白/让两子"即开局。
//让两子模式: AI 执白, 玩家执黑先连续落两子(白方首轮不应手), 再由 AI 应手。
//也支持命令行跳过菜单直接开局: gomoku_gui.exe [-t 毫秒] [-d 深度] [-w 人执黑] [-nnue]
//对局中: U=悔棋 R=回到菜单重选 Q=退出
//AI 在后台线程思考, 用 PostMessage 通知主线程落子; 另有看门狗硬超时兜底(返回合法落点)
//2026-12-18 课程设计展示升级: 胜率条/用时/比分/档位扩展/NNUE开关/音效/落子动画/硬超时兜底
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
#include"nnue.h"

//==========界面常量==========
const int CELL=36,MARG=36;                 //格距/边距
const int WD=MARG*2+CELL*(N-1)+230;        //窗口宽(棋盘+右侧信息栏)
const int HG=MARG*2+CELL*(N-1)+80;         //窗口高
int timeMs=3000,dep=64,humanColor=2;       //思考毫秒/深度上限/人执子(2=白,1=黑)
//2026-12-16 修复: 原深度上限=10, 提速后开局/分支少的局面 0.4s 就搜满 10 层提前返回(秒下),
//时间预算用不完; 改为 64 让时间预算成为唯一上限(实际到时间才停)
int gHandicap=0;                           //让子模式: 0=关, 2=AI让两子(人执黑先连走两手)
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

//==========菜单/界面状态==========
#define ST_MENU 0
#define ST_PLAY 1
int gState=ST_MENU;                        //0=选单 1=对局
int gLevel=1;                              //0快 1标准 2强 3大师
int gAgg=0;                                //0标准 1进攻(默认关,仅供娱乐)
int gGen=0;                                //对局代号: 旧线程回传的着法按此作废
const int NLV=4;
const int LVT[NLV]={800,3000,8000,15000};  //四档思考时间
bool gNnue=0;                              //2026-12-18: 神经网络(NNUE)评估开关, 默认关(手工评估更稳)
bool gSound=true;                          //音效开关
bool gOver=false;                          //本局是否结束
int gWins=0,gLosses=0,gDraws=0;            //本次程序运行内的战绩
int lastThinkMs=0;                         //上一步AI实际思考耗时(毫秒)
int thinkSide=0;                           //开始思考时的行棋方(硬超时恢复用)
DWORD thinkStart=0;                        //开始思考的时刻(GetTickCount)
HANDLE hThink=NULL;                        //AI线程句柄(硬超时兜底可终止)
int thinkSnap[25][25];                     //开始思考时的盘面快照
int gTick=0;                               //动画节拍
HFONT gFont=NULL;

//菜单按钮矩形
const RECT RC_BLACK={200,84,390,134};
const RECT RC_WHITE={416,84,606,134};
const RECT RC_LET2={200,144,606,190};      //AI 让两子: 我执黑先走两手
const RECT RC_LV[NLV]={{112,236,250,282},{262,236,400,282},{412,236,550,282},{562,236,700,282}};
const RECT RC_STYLE[2]={{200,322,390,368},{416,322,606,368}};
const RECT RC_EVAL[2]={{116,408,392,454},{414,408,690,454}};
const RECT RC_SND={200,470,606,514};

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
void label(HDC hdc,int y,const wchar_t*t){
	RECT rc;GetClientRect(g_hw,&rc);
	SIZE sz;GetTextExtentPoint32W(hdc,t,wcslen(t),&sz);
	SetTextColor(hdc,RGB(120,108,92));
	TextOutW(hdc,(rc.right-sz.cx)/2,y,t,wcslen(t));
	SetTextColor(hdc,RGB(40,30,20));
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
		TextOutW(hdc,(rc.right-sz.cx)/2,38,t,wcslen(t));
	}
	label(hdc,58,L"先选思考强度/评估方式，再点执子或让两子开始对局");
	btn(hdc,RC_BLACK,L"执黑 · 先手",false);
	btn(hdc,RC_WHITE,L"执白 · 后手",false);
	btn(hdc,RC_LET2,L"AI 让两子 · 我执黑先走两手",false);
	label(hdc,210,L"思考强度");
	btn(hdc,RC_LV[0],L"快速 0.8s",gLevel==0);
	btn(hdc,RC_LV[1],L"标准 3s",gLevel==1);
	btn(hdc,RC_LV[2],L"强力 8s",gLevel==2);
	btn(hdc,RC_LV[3],L"大师 15s",gLevel==3);
	label(hdc,296,L"AI 风格(进攻模式会减弱防守,仅供娱乐)");
	btn(hdc,RC_STYLE[0],L"标准 · 均衡",gAgg==0);
	btn(hdc,RC_STYLE[1],L"进攻 · 抢先",gAgg==1);
	label(hdc,382,L"AI 评估(神经网络为自训 NNUE, 默认关; 打开后首手载入约1秒)");
	btn(hdc,RC_EVAL[0],L"手工棋型评估(默认)",!gNnue);
	btn(hdc,RC_EVAL[1],L"神经网络 NNUE(实验)",gNnue);
	btn(hdc,RC_SND,gSound?L"音效: 开":L"音效: 关",false);
	label(hdc,530,L"对局中按 R 可回到本页重选，Q 退出；U 悔棋");
	label(hdc,556,L"让两子：你执黑先连续落两子，再由 AI 执白应手");
}

//==========对局画面辅助==========
//估算人类胜率(0~100), 未知返回 -1。lastScore 是搜索方(即AI方)视角分, 取负得人类视角
double humanWinRate(){
	if(lastScore==0||gOver||aiThinking)return -1;
	int hs=-lastScore;
	if(hs>WINV-1000)return 100.0;
	if(hs<-(WINV-1000))return 0.0;
	double p=1.0/(1.0+exp(-(double)hs/3000.0)); //尺度3000: 初始天元劣势(-5300)约85%, 避免一开局就顶满
	return p*100.0;
}
void gameOverNotify(int who){ //1=人胜 2=AI胜 0=和
	if(gOver)return;
	gOver=true;
	if(who==1){gWins++;sprintf(stLine,"You win! (5 in a row)");}
	else if(who==2){gLosses++;sprintf(stLine,"AI wins! (5 in a row)");}
	else {gDraws++;sprintf(stLine,"Draw! (board full)");}
	if(gSound){if(who==1)Beep(990,70);else if(who==2)Beep(330,90);}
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
	//最后一手红圈(带呼吸动画)
	if(lastMv){
		int sx=b2sx(lastMv%100),sy=b2sy(lastMv/100);
		int grow=(gTick%10)<5?(gTick%10):(9-(gTick%10));
		int rr=7+grow/2;
		HPEN rp=CreatePen(PS_SOLID,2,RGB(220,30,30));
		HPEN orp=(HPEN)SelectObject(hdc,rp);
		Ellipse(hdc,sx-rr,sy-rr,sx+rr,sy+rr);
		SelectObject(hdc,orp);DeleteObject(rp);
	}
	SelectObject(hdc,op);DeleteObject(gp);
	//右侧信息栏
	int ix=MARG+(N-1)*CELL+34;
	SetBkMode(hdc,TRANSPARENT);
	SetTextColor(hdc,RGB(40,30,20));
	tw(hdc,ix,18,L"无禁手五子棋 AI");
	SetTextColor(hdc,RGB(110,100,85));
	tw(hdc,ix,44,L"规则:无禁手 长连算胜");
	{
		wchar_t b2[128];
		wsprintfW(b2,L"你执:%s   AI执:%s",humanColor==1?L"黑(X)":L"白(O)",humanColor==1?L"白(O)":L"黑(X)");
		SetTextColor(hdc,RGB(40,30,20));tw(hdc,ix,70,b2);
	}
	{
		wchar_t b2[128];
		static const wchar_t*LVN[4]={L"快速",L"标准",L"强力",L"大师"};
		wsprintfW(b2,L"思考:%dms/步  档位:%s",timeMs,LVN[gLevel<0?0:(gLevel>3?3:gLevel)]);
		SetTextColor(hdc,RGB(110,100,85));tw(hdc,ix,96,b2);
	}
	SetTextColor(hdc,RGB(110,100,85));
	tw(hdc,ix,122,obLoaded?L"开局库:已加载":L"开局库:未加载");
	tw(hdc,ix,148,gAgg?L"风格:进攻(防守减弱)":L"风格:标准");
	{
		wchar_t b2[128];
		wsprintfW(b2,L"评估:%s",gNnue?L"神经网络(NNUE)":L"手工棋型");
		tw(hdc,ix,174,b2);
	}
	if(gHandicap==2){
		wchar_t b2[128];
		int left=(int)hist.size()<2?2-(int)hist.size():0;
		if(left>0)wsprintfW(b2,L"让两子:你先走%d手",left);
		else wsprintfW(b2,L"让两子:已生效");
		SetTextColor(hdc,RGB(190,85,20));
		tw(hdc,ix,200,b2);
		SetTextColor(hdc,RGB(40,30,20));
	}
	{
		SetTextColor(hdc,RGB(40,30,20));
		if(aiThinking){
			wchar_t b2[64];wcscpy(b2,L"AI 思考中");int n=(gTick/3)%4;
			for(int k=0;k<n;k++)wcscat(b2,L"."); //wsprintf的%.*s不支持宽字符精度, 手动拼点
			tw(hdc,ix,228,b2);
		}else if(lastMv){
			wchar_t b2[128];
			wsprintfW(b2,L"末手: 行%d 列%d",lastMv/100,lastMv%100);
			tw(hdc,ix,228,b2);
		}
	}
	if(lastNodes>0){ //2026-12-16: 显示上一步完整搜完的层数, 方便确认用满了思考时间
		wchar_t b2[128];
		wsprintfW(b2,L"深度:%d层  节点:%d千",lastDepth,(int)(lastNodes/1000));
		SetTextColor(hdc,RGB(110,100,85));
		tw(hdc,ix,252,b2);
	}
	if(lastThinkMs>0){
		wchar_t b2[128];
		wsprintfW(b2,L"AI用时: %d.%02ds",lastThinkMs/1000,(lastThinkMs%1000)/10); //wsprintf不支持%f
		SetTextColor(hdc,RGB(110,100,85));
		tw(hdc,ix,274,b2);
	}
	//估算胜率条
	{
		double wr=humanWinRate();
		int bx=ix,by=332,bw=194,bh=18;
		SetTextColor(hdc,RGB(40,30,20));
		tw(hdc,ix,304,L"局面评估(估算胜率)");
		HBRUSH bg=CreateSolidBrush(RGB(244,236,224));
		RECT rb={bx,by,bx+bw,by+bh};FillRect(hdc,&rb,bg);DeleteObject(bg);
		if(wr>=0){
			int wpx=(int)(bw*wr/100.0+0.5);
			HBRUSH fb=CreateSolidBrush(RGB(70,130,200));
			RECT rf={bx,by,bx+wpx,by+bh};FillRect(hdc,&rf,fb);DeleteObject(fb);
		}
		HPEN bp=CreatePen(PS_SOLID,1,RGB(120,110,95));
		HPEN obp=(HPEN)SelectObject(hdc,bp);
		HBRUSH nb=(HBRUSH)GetStockObject(NULL_BRUSH); //空心画框, 不覆盖已填的蓝色进度
		HBRUSH obb=(HBRUSH)SelectObject(hdc,nb);
		Rectangle(hdc,bx,by,bx+bw,by+bh);
		SelectObject(hdc,obp);SelectObject(hdc,obb);DeleteObject(bp);
		wchar_t b2[128];
		if(wr>=0){
			int hp=(int)(wr+0.5);
			wsprintfW(b2,L"你 %d%%  /  AI %d%%",hp,100-hp);
			SetTextColor(hdc,RGB(40,30,20));tw(hdc,ix,356,b2);
		}else{
			SetTextColor(hdc,RGB(150,140,125));tw(hdc,ix,356,L"等待搜索...");
		}
	}
	{
		wchar_t b2[128];
		wsprintfW(b2,L"战绩: 你%d胜 AI%d胜 和%d",gWins,gLosses,gDraws);
		SetTextColor(hdc,RGB(40,30,20));tw(hdc,ix,384,b2);
	}
	if(stLine[0]){
		SetTextColor(hdc,gOver?RGB(190,60,30):RGB(150,90,30));
		TextOutA(hdc,ix,410,stLine,strlen(stLine));
	}
	SetTextColor(hdc,RGB(150,140,125));
	tw(hdc,ix,446,L"点击落子  U=悔棋");
	tw(hdc,ix,470,L"R=重开(回菜单)  Q=退出");
}

void drawAll(HWND hw){
	PAINTSTRUCT ps;HDC hdc=BeginPaint(hw,&ps);
	HFONT of=(HFONT)SelectObject(hdc,uiFont());
	if(gState==ST_MENU)drawMenu(hdc);else drawBoard(hdc);
	SelectObject(hdc,of);
	EndPaint(hw,&ps);
}

//==========NNUE 评估开关==========
void applyNnue(){
	if(gNnue){
		const char*cands[]={"_nnue/models/mix6_57k_3k_full.bin","../_nnue/models/mix6_57k_3k_full.bin","models/mix6_57k_3k_full.bin","../models/mix6_57k_3k_full.bin","weights.bin"};
		const char*p="weights.bin";
		for(int i=0;i<5;i++)if(GetFileAttributesA(cands[i])!=INVALID_FILE_ATTRIBUTES){p=cands[i];break;}
		char eb[512];snprintf(eb,sizeof eb,"NNUEFILE=%s",p);_putenv(eb); //MinGW g++4.9无_putenv_s
		_putenv("NNUE=1");
		nnueSetEnabled(1);
	}else nnueSetEnabled(0);
}

//==========开始新局==========
//handicap: 0=普通对局; 2=AI让两子(人执黑先连走两子, 白方首轮pass, 再由AI应手)
void startGame(int human,int handicap=0){
	gGen++;                                  //代号+1: 上一局还在跑的线程回传的着法将被丢弃
	evSetAggMode(gAgg);                      //2026-11-05:菜单所选风格落地到评估系数
	applyNnue();
	humanColor=human;
	gHandicap=handicap;
	gOver=false;lastScore=0;lastNodes=0;lastBook=0;lastThinkMs=0;stLine[0]=0;
	clr();lastMv=0;
	if(human==2){put(8,8);lastMv=808;}       //人执白: AI执黑先下天元
	syncDisp();                              //棋局初态写入快照
	hist.clear();                            //新局: 清空悔棋历史
	gState=ST_PLAY;
	InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
}

//==========AI线程==========
#define WM_AIMOVE    (WM_USER+1)
#define WM_AIFALLBACK (WM_USER+2)
DWORD WINAPI aiThread(LPVOID pv){ //后台思考,只算着法不碰界面
	int gen=(int)(size_t)pv;
	if(const char*e=getenv("TEST_STUCK_MS")){ //仅测试: 模拟搜索卡死, 验证GUI硬超时兜底
		Sleep((DWORD)atoi(e));
	}
	int c=pl;
	int sc=0,mv=0;
	DWORD t0=GetTickCount();
	//开局库:黑方走前查询
	if(c==1&&obLoaded){
		int bsc;int bmv=OB.query(bsc);
		if(bmv&&legal(bmv/100,bmv%100)){mv=bmv;sc=bsc;lastBook=1;}
	}
	bool fb=false;
	if(!mv){
		mv=searchBest(dep,100000000LL,timeMs,sc);lastBook=0; //2026-12-16: 节点上限3M对3s/8s档太小, 会撞上限提前落子, 提到1亿让时间预算主导
		if(!mv||mv/100<1||mv/100>N||mv%100<1||mv%100>N||!legal(mv/100,mv%100)){ //2026-12-18: 超时/无返回落点兜底
			mv=fallbackMove();sc=0;fb=true;
		}
	}
	lastScore=fb?0:sc;lastNodes=sNodes;lastThinkMs=(int)(GetTickCount()-t0);
	PostMessage(g_hw,fb?WM_AIFALLBACK:WM_AIMOVE,(WPARAM)mv,(LPARAM)gen);
	return 0;
}
void startAI(){
	if(aiThinking||gOver)return;
	syncDisp();                              //线程启动前锁存真实局面
	memcpy(thinkSnap,disp,sizeof disp);      //硬超时恢复用的盘面快照
	thinkSide=pl;thinkStart=GetTickCount();
	if(hThink){CloseHandle(hThink);hThink=NULL;}
	lastScore=0;aiThinking=1;gTick=0;
	InvalidateRect(g_hw,NULL,0);
	hThink=CreateThread(NULL,0,aiThread,(LPVOID)(size_t)gGen,0,NULL);
}

//==========悔棋==========
//撤一手: 清格子 + 行棋方翻回 + 重算包围框 + 刷新显示快照
bool undoOne(){
	if(hist.empty())return false;
	pair<int,int> m=hist.back();hist.pop_back();
	bd[m.first][m.second]=0;
	if(gHandicap==2){ //让两子: 前两手黑连走(第1手后仍轮到黑), 之后正常交替; 按剩余手数重算行棋方
		int n=(int)hist.size();
		pl=(n<=1)?1:(n%2==0?2:1);
	}else pl=3-pl;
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
	if(gHandicap==2){
		if(hist.size()<=1){                     //让子阶段只剩第1手: 直接撤回到空盘
			undoOne();gOver=false;
			InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
			return;
		}
		if(pl!=humanColor)return;               //只在自己回合可悔
		undoOne();undoOne();gOver=false;        //撤 AI 应手 + 自己上一手(让子第2手/普通手)
		InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
		return;
	}
	int steps=0,p=pl;
	while(steps<2&&steps<(int)hist.size()){
		p=3-p;steps++;
		if(p==humanColor)break;
	}
	if(p!=humanColor)return;                    //比如人执白只剩天元那手, 撤了会轮到黑方卡住
	for(int i=0;i<steps;i++)undoOne();
	gOver=false;
	InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
}

//==========窗口过程==========
LRESULT CALLBACK wndProc(HWND hw,UINT msg,WPARAM wp,LPARAM lp){
	switch(msg){
	case WM_PAINT:drawAll(hw);return 0;
	case WM_TIMER:{
		if(wp==1){
			gTick++;
			if(gState==ST_PLAY){
				//硬超时看门狗: 正常搜索受时间预算约束; 万一卡死(如模拟测试)超过2倍预算+2s就强制兜底
				if(aiThinking&&GetTickCount()-thinkStart>(DWORD)(timeMs*2+2000)){
					if(hThink){TerminateThread(hThink,0);CloseHandle(hThink);hThink=NULL;}
					memcpy(bd,thinkSnap,sizeof bd);pl=thinkSide;syncBBox();
					aiThinking=0;gGen++;
					int mv=fallbackMove();
					lastScore=0;lastNodes=0;lastBook=0;lastThinkMs=(int)GetTickCount()-(int)thinkStart;
					if(mv&&mv/100>=1&&mv/100<=N&&mv%100>=1&&mv%100<=N&&legal(mv/100,mv%100)){
						put(mv/100,mv%100);lastMv=mv;syncDisp();hist.push_back(make_pair(mv/100,mv%100));
						sprintf(stLine,"超时兜底: 已合法落子");
						if(win(mv/100,mv%100))gameOverNotify(2);
						else if((int)hist.size()>=N*N)gameOverNotify(0);
					}else gameOverNotify(0);
				}
				if(aiThinking||lastMv)InvalidateRect(hw,NULL,0);
			}
		}
		return 0;
	}
	case WM_LBUTTONDOWN:{
		int px=LOWORD(lp),py=HIWORD(lp);
		if(gState==ST_MENU){
			bool changed=true;
			for(int i=0;i<NLV;i++)if(hit(RC_LV[i],px,py)){gLevel=i;timeMs=LVT[i];break;}
			if(hit(RC_STYLE[0],px,py)){gAgg=0;evSetAggMode(0);}
			if(hit(RC_STYLE[1],px,py)){gAgg=1;evSetAggMode(1);}
			if(hit(RC_EVAL[0],px,py)){gNnue=false;applyNnue();}
			if(hit(RC_EVAL[1],px,py)){gNnue=true;applyNnue();}
			if(hit(RC_SND,px,py)){gSound=!gSound;}
			InvalidateRect(hw,NULL,0);
			if(hit(RC_BLACK,px,py)){startGame(1,0);break;}
			if(hit(RC_WHITE,px,py)){startGame(2,0);break;}
			if(hit(RC_LET2,px,py)){startGame(1,2);break;}
			(void)changed;
			break;
		}
		if(gOver)break;
		int x=s2by(HIWORD(lp)),y=s2bx(LOWORD(lp)); //行号取自纵像素(HIWORD), 列号取自横像素(LOWORD)
		if(aiThinking||pl!=humanColor||!legal(x,y))break; //2026-11-02 aiThinking 先判: 思考期间 bd 正被搜索线程改, 不该读
		put(x,y);lastMv=x*100+y;syncDisp();hist.push_back(make_pair(x,y));lastScore=0;
		if(gSound)Beep(760,28);
		if(win(x,y)){
			gameOverNotify(1);
			InvalidateRect(hw,NULL,0);UpdateWindow(hw);break;
		}
		if((int)hist.size()>=N*N){
			gameOverNotify(0);
			InvalidateRect(hw,NULL,0);UpdateWindow(hw);break;
		}
		if(gHandicap==2&&hist.size()<2){        //让两子: 第1手后白方不应手, 行棋方翻回黑, 等玩家下第2手
			pl=1;
			InvalidateRect(hw,NULL,0);UpdateWindow(hw);
			break;
		}
		startAI();
		break;
	}
	case WM_AIMOVE:
	case WM_AIFALLBACK:{
		if((int)lp!=gGen)break;              //上一局/已超时作废的线程, 丢弃其迟到结果
		if(hThink){CloseHandle(hThink);hThink=NULL;}
		int mv=(int)wp;
		aiThinking=0;
		if(gOver)break;
		if(mv>0&&mv/100>=1&&mv/100<=N&&mv%100>=1&&mv%100<=N&&legal(mv/100,mv%100)){
			put(mv/100,mv%100);lastMv=mv;syncDisp();hist.push_back(make_pair(mv/100,mv%100));
			if(gSound)Beep(540,28);
			if(win(mv/100,mv%100))gameOverNotify(2);
			else if((int)hist.size()>=N*N)gameOverNotify(0);
			else if(msg==WM_AIFALLBACK)sprintf(stLine,"超时兜底: 已合法落子");
			else stLine[0]=0;
		}else{
			gameOverNotify(0);
		}
		InvalidateRect(hw,NULL,0);UpdateWindow(hw);
		break;
	}
	case WM_CHAR:
		if(wp=='q'||wp=='Q')PostQuitMessage(0);
		else if((wp=='u'||wp=='U')&&!aiThinking)undoMove();
		else if((wp=='r'||wp=='R')&&!aiThinking){gState=ST_MENU;stLine[0]=0;InvalidateRect(hw,NULL,0);}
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
			else if(tk[i]=="-let2"){humanColor=1;gHandicap=2;cmdMode=true;} //命令行直接开让两子模式
			else if(tk[i]=="-a"){gAgg=1;cmdMode=true;}   //命令行直接开进攻模式
			else if(tk[i]=="-nnue"){gNnue=1;}            //2026-12-18: 命令行开神经网络评估
		}
	}
	if(getenv("NNUE")&&atoi(getenv("NNUE")))gNnue=true;
	//加载开局库: RenLib 官方黑必胜定式优先, 连珠全开局树补充
	OB.initZob();
	if(OB.loadSequences("../books/renlib/renlib_black.txt"))obLoaded=1;
	OB.loadSequences("../books/renlib/renlib_all.txt",true);
	//注册窗口类
	WNDCLASSEXW wc={sizeof(WNDCLASSEXW)};
	wc.lpfnWndProc=wndProc;wc.hInstance=hInst;wc.lpszClassName=L"GomokuWnd";
	wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hbrBackground=(HBRUSH)GetStockObject(WHITE_BRUSH);
	RegisterClassExW(&wc);
	g_hw=CreateWindowW(L"GomokuWnd",L"五子棋 AI(无禁手 · VCF/VCT · NNUE可选)",
		WS_OVERLAPPEDWINDOW^WS_THICKFRAME^WS_MAXIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,WD,HG,
		NULL,NULL,hInst,NULL);
	ShowWindow(g_hw,sw);UpdateWindow(g_hw);
	SetTimer(g_hw,1,100,NULL);               //动画节拍 + 硬超时看门狗
	clr();
	evSetAggMode(gAgg);
	if(cmdMode){                             //命令行给了参数: 直接开局, 不走菜单
		gState=ST_PLAY;
		if(humanColor==2){put(8,8);lastMv=808;}
		applyNnue();
	}else{                                   //默认: 进菜单等人选
		gState=ST_MENU;timeMs=LVT[gLevel];
	}
	InvalidateRect(g_hw,NULL,0);UpdateWindow(g_hw);
	MSG m;
	while(GetMessage(&m,NULL,0,0)){TranslateMessage(&m);DispatchMessage(&m);}
	return 0;
}

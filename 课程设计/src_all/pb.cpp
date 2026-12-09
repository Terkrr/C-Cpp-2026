#include<bits/stdc++.h>
using namespace std;
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include<windows.h>
#include"pb.h"
#include"board.h"

static HANDLE gW=0,gR=0; //子进程 stdin 写端 / stdout 读端
static PROCESS_INFORMATION gPI;
static bool gRun=0;
int gPBEval=0;   //最近一次搜索的 INFO EVAL(引擎口径)
int gPBWin=0;    //最近一次搜索的 INFO WINRATE*10000
int pbLastEval(){return gPBEval;}
int pbLastWin(){return gPBWin;}
vector<int> gPBH; //按落子顺序记录(内部坐标 x*100+y)
void pbHistClear(){gPBH.clear();}
void pbHistPush(int m){gPBH.push_back(m);}

static void wl(const string&s){
	if(getenv("PBMON"))fprintf(stderr,"SEND[%s]\n",s.c_str());
	string t=s+"\n";
	DWORD n=0;
	WriteFile(gW,t.c_str(),(DWORD)t.size(),&n,NULL);
}
//读一行:用 PeekNamedPipe 轮询避免阻塞在无输出的引擎上
static string rl(int timeoutMs){
	string s;
	DWORD t0=GetTickCount();
	while(1){
		DWORD avail=0;
		if(!PeekNamedPipe(gR,NULL,0,NULL,&avail,NULL))return "";
		if(avail==0){
			if((int)(GetTickCount()-t0)>timeoutMs)return "";
			Sleep(1);
			continue;
		}
		char c;
		DWORD n=0;
		if(!ReadFile(gR,&c,1,&n,NULL)||n==0)return "";
		if(c=='\n'){
			while(!s.empty()&&s[s.size()-1]=='\r')s.erase(s.size()-1);
			return s;
		}
		s.push_back(c);
		if(s.size()>8192)return s;
		if((int)(GetTickCount()-t0)>timeoutMs)return "";
	}
}

int pbStart(PbEngine&e,const string&exe,const string&workdir,int size,int turnMs,int thread){
	memset(&e,0,sizeof e);
	HANDLE piR=0,poW=0;
	SECURITY_ATTRIBUTES sa;
	sa.nLength=sizeof sa;
	sa.bInheritHandle=TRUE;
	sa.lpSecurityDescriptor=NULL;
	if(!CreatePipe(&piR,&gW,&sa,0))return -1;
	if(!CreatePipe(&gR,&poW,&sa,0))return -1;
	SetHandleInformation(gW,HANDLE_FLAG_INHERIT,0);
	SetHandleInformation(gR,HANDLE_FLAG_INHERIT,0);

	STARTUPINFOA si;
	memset(&si,0,sizeof si);
	si.cb=sizeof si;
	si.dwFlags=STARTF_USESTDHANDLES;
	si.hStdInput=piR;
	si.hStdOutput=poW;
	si.hStdError=poW;

	string cmd="\""+exe+"\"";
	vector<char>cb(cmd.begin(),cmd.end());
	cb.push_back(0);
	if(!CreateProcessA(NULL,&cb[0],NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,workdir.c_str(),&si,&gPI)){
		CloseHandle(gW);CloseHandle(gR);
		return -1;
	}
	CloseHandle(piR);CloseHandle(poW);
	gRun=true;

	wl("START "+to_string(size));
	wl("INFO timeout_match 600000");
	wl("INFO timeout_turn "+to_string(turnMs));
	wl("INFO max_memory 1000000000");
	if(thread>1)wl("INFO thread_num "+to_string(thread));
	wl("INFO game_type 1"); //1=freestyle(无禁手),匹配本项目规则
	wl("INFO show_detail 2"); //输出 INFO EVAL/WINRATE, 供标定工具读取
	//等 OK:引擎启动要加载网络模型,给足时间
	for(int i=0;i<400;i++){
		string s=rl(50);
		if(s=="OK"||s.find("OK")==0)break;
	}
	e.pi=&gPI;e.hi=&gW;e.ho=&gR;e.sz=size;e.ms=turnMs;e.ok=1;
	return 0;
}

int pbThink(PbEngine&e,int timeoutMs){
	if(!gRun)return 0;
	wl("BOARD");
	int cnt=0,stones=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(bd[x][y])stones++;
	if((int)gPBH.size()==stones){
		// Piskvork 协议要求按落子顺序列子; 颜色由奇偶决定(第1手黑, 第2手白)
		for(int i=0;i<(int)gPBH.size();i++){
			int m=gPBH[i];
			wl(to_string(m/100-1)+","+to_string(m%100-1)+","+to_string(i%2==0?1:2));
			cnt++;
		}
	}else{
		// history 与盘面不一致(异常), 退回坐标遍历
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			if(!bd[x][y])continue;
			wl(to_string(x-1)+","+to_string(y-1)+","+to_string(bd[x][y]));
			cnt++;
		}
	}
	wl("DONE");
	(void)cnt;
	//不发 END:实测 Rapfi 收到 END 后会把本局判为"已结束",后续 BOARD 全部无效(返回空)
	//只发 BOARD+DONE 时引擎正常思考并回一手,可反复调用
	//跳过 MESSAGE/DEBUG 等行,取第一个 "x,y"
	gPBEval=0;gPBWin=0;
	DWORD t0=GetTickCount();
	while((int)(GetTickCount()-t0)<timeoutMs){
		string s=rl(max(50,(int)(timeoutMs-(GetTickCount()-t0))));
		if(s.empty())return 0;
		if(getenv("PBMON"))fprintf(stderr,"LINE[%s]\n",s.c_str());
		//INFO EVAL/WINRATE 不含逗号, 必须在"含逗号才算着法"的过滤之前解析
		if(s.rfind("INFO EVAL ",0)==0){
			//注意: 终局分是 "M3"/"-M2" 这类字符串, atoi 会读成 0, 必须单独解析
			const char*t=s.c_str()+10;
			int sg=1;
			while(*t==' ')t++;
			if(*t=='-'){sg=-1;t++;}
			if(*t=='M'||*t=='m'){int k=atoi(t+1);gPBEval=sg*(50000-k*100);}
			else gPBEval=sg*atoi(t);
			continue;
		}
		if(s.rfind("INFO WINRATE ",0)==0){gPBWin=(int)(atof(s.c_str()+13)*10000);continue;}
		int p=-1;
		for(int i=0;i<(int)s.size();i++)if(s[i]==','){p=i;break;}
		if(p<=0||p+1>=(int)s.size())continue;
		if(s.find("MESSAGE")!=string::npos)continue;
		int x=-1,y=-1;
		bool ok=1;
		for(int i=0;i<p;i++){
			if(!isdigit((unsigned char)s[i])){ok=0;break;}
		}
		if(!ok)continue;
		x=atoi(s.substr(0,p).c_str());
		int q=p+1;
		while(q<(int)s.size()&&isdigit((unsigned char)s[q]))q++;
		y=atoi(s.substr(p+1,q-p-1).c_str());
		if(x<0||x>=N||y<0||y>=N)continue;
		return (x+1)*100+(y+1);
	}
	return 0;
}

void pbStop(PbEngine&e){
	if(!gRun)return;
	wl("QUIT");
	Sleep(20);
	if(e.pi){
		PROCESS_INFORMATION*pi=(PROCESS_INFORMATION*)e.pi;
		TerminateProcess(pi->hProcess,0);
		CloseHandle(pi->hProcess);
		CloseHandle(pi->hThread);
	}
	if(gW)CloseHandle(gW);
	if(gR)CloseHandle(gR);
	gW=gR=0;gRun=false;
	e.ok=0;
}

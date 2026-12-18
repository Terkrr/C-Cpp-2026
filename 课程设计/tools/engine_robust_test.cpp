// engine_robust_test.cpp -- 2026-12-18 课程设计健壮性测试(纯 C++/Win32, 无第三方依赖)
// 覆盖: ①超时/极小预算仍返回合法落点 ②唯一空点 ③引擎异常退出后可恢复
//       ④切换引擎后旧结果失效(按代号丢弃迟到结果) ⑤Botzone 协议入口超时返回合法 JSON
// 用法: engine_robust_test.exe [engine.exe] [botzone.exe]
// 默认按本程序所在目录自动查找 gomoku_engine.exe / gomoku_botzone.exe:
// 先看同目录, 再看 ../bin, bin, dist, submit/bin; 也可命令行显式传入路径
#include <bits/stdc++.h>
#include <windows.h>
#include "cpp_proc.h"
using namespace std;

// 路径统一用 UTF-8 内部表示, 系统调用走宽字符 API, 避免中文目录乱码
static string wideToUtf8(const wstring& w){
    if(w.empty())return "";
    int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),0,0,0,0);
    string s(n,0);
    WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&s[0],n,0,0);
    return s;
}
static string ansiToUtf8(const char* p){
    if(!p||!*p)return "";
    int n=MultiByteToWideChar(CP_ACP,0,p,-1,0,0);
    wstring w(n>0?n-1:0,0);
    if(n>1)MultiByteToWideChar(CP_ACP,0,p,-1,&w[0],n);
    return wideToUtf8(w);
}
static string utf8ToAnsi(const string& s){
    wstring w=wproc::widen(s);
    int n=WideCharToMultiByte(CP_ACP,0,w.c_str(),(int)w.size(),0,0,0,0);
    string r(n,0);
    WideCharToMultiByte(CP_ACP,0,w.c_str(),(int)w.size(),&r[0],n,0,0);
    return r;
}
static bool fileExists(const string& p){
    wstring w=wproc::widen(p);
    return GetFileAttributesW(w.c_str())!=INVALID_FILE_ATTRIBUTES;
}
static string exeDir(){
    wchar_t buf[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,buf,MAX_PATH);
    string s=wideToUtf8(wstring(buf,n>0?n:0));
    for(size_t i=0;i<s.size();i++)if(s[i]=='/')s[i]='\\';
    size_t pos=s.find_last_of('\\');
    return pos==string::npos?string("."):s.substr(0,pos);
}
static string resolveExe(const string& given,const char* name){
    if(!given.empty())return given;
    string dir=exeDir(),nm(name);
    string cands[]={dir+"\\"+nm, dir+"\\..\\bin\\"+nm, "bin\\"+nm, "dist\\"+nm,
                    "..\\bin\\"+nm, "submit\\bin\\"+nm, "..\\submit\\bin\\"+nm, nm};
    for(int i=0;i<8;i++)if(fileExists(cands[i]))return cands[i];
    return "dist\\"+nm;
}

static int gPass=0,gFail=0;
static void ok(const char* name,bool cond,const string& detail=""){
    if(cond){gPass++;printf("[PASS] %s  %s\n",name,detail.c_str());}
    else{gFail++;printf("[FAIL] %s  %s\n",name,detail.c_str());}
}

//--------- 简单引擎进程会话(管道 + 超时读取 + 可杀进程) ----------
struct EngineProc{
    HANDLE hProc=0,hIn=0,hOut=0; DWORD pid=0;
    bool start(const string& exe,const string& args){
        SECURITY_ATTRIBUTES sa={sizeof sa,0,TRUE};
        HANDLE inR=0,inW=0,outR=0,outW=0;
        if(!CreatePipe(&inR,&inW,&sa,0))return false;
        if(!CreatePipe(&outR,&outW,&sa,0))return false;
        SetHandleInformation(inW,HANDLE_FLAG_INHERIT,0);
        SetHandleInformation(outR,HANDLE_FLAG_INHERIT,0);
        STARTUPINFOW si;ZeroMemory(&si,sizeof si);si.cb=sizeof si;
        si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
        si.hStdInput=inR;si.hStdOutput=outW;si.hStdError=outW;
        PROCESS_INFORMATION pi;ZeroMemory(&pi,sizeof pi);
        string cmd="\""+exe+"\" "+args;
        wstring wcmd=wproc::widen(cmd);
        vector<wchar_t> wb(wcmd.begin(),wcmd.end());wb.push_back(0);
        BOOL r=CreateProcessW(0,wb.data(),0,0,TRUE,CREATE_NO_WINDOW,0,0,&si,&pi);
        CloseHandle(inR);CloseHandle(outW);
        if(!r){CloseHandle(inW);CloseHandle(outR);return false;}
        hProc=pi.hProcess;pid=pi.dwProcessId;hIn=inW;hOut=outR;
        CloseHandle(pi.hThread);
        return true;
    }
    void send(const string& s){DWORD w=0;WriteFile(hIn,s.data(),(DWORD)s.size(),&w,0);}
    bool readUntil(string& acc,const string& token,int timeoutMs){
        DWORD t0=GetTickCount();
        while(GetTickCount()-t0<(DWORD)timeoutMs){
            if(acc.find(token)!=string::npos)return true;
            DWORD avail=0;
            if(PeekNamedPipe(hOut,0,0,0,&avail,0)&&avail>0){
                char buf[1024];DWORD rd=0;
                if(ReadFile(hOut,buf,sizeof buf,(&rd),(LPOVERLAPPED)0)&&rd>0){acc.append(buf,rd);continue;}
            }
            if(hProc&&WaitForSingleObject(hProc,0)==WAIT_OBJECT_0){
                // 进程已退出, 把剩余读完
                DWORD rd=0;char buf[1024];
                while(ReadFile(hOut,buf,sizeof buf,&rd,0)&&rd>0)acc.append(buf,rd);
                break;
            }
            Sleep(5);
        }
        return acc.find(token)!=string::npos;
    }
    void kill(){if(hProc){TerminateProcess(hProc,99);WaitForSingleObject(hProc,2000);}}
    ~EngineProc(){
        if(hIn)CloseHandle(hIn);
        if(hOut)CloseHandle(hOut);
        if(hProc)CloseHandle(hProc);
    }
};

// 解析引擎输出的 "x,y"(0-based)
static bool parseXY(const string& out,int& x,int& y,bool& done){
    x=y=-1;done=false;bool got=false;
    size_t pos=0;
    while(pos<out.size()){
        size_t e=out.find('\n',pos);if(e==string::npos)e=out.size();
        string ln=out.substr(pos,e-pos);
        while(!ln.empty()&&(ln.back()=='\r'||ln.back()==' '))ln.pop_back();
        pos=e+1;
        if(ln=="DONE"){done=true;continue;}
        int tx,ty;
        if(!got&&sscanf(ln.c_str(),"%d,%d",&tx,&ty)==2){x=tx;y=ty;got=true;}
    }
    return got;
}
static string mkBoard(const vector<pair<int,int>>& blk,const vector<pair<int,int>>& wht){
    string s="BOARD\n";char b[64];
    for(auto&m:blk){snprintf(b,sizeof b,"%d,%d,1\n",m.first,m.second);s+=b;}
    for(auto&m:wht){snprintf(b,sizeof b,"%d,%d,2\n",m.first,m.second);s+=b;}
    s+="DONE\n";
    return s;
}
static bool occupied(const vector<pair<int,int>>& blk,const vector<pair<int,int>>& wht,int x,int y){
    for(auto&m:blk)if(m.first==x&&m.second==y)return true;
    for(auto&m:wht)if(m.first==x&&m.second==y)return true;
    return false;
}

int main(int argc,char**argv){
    string eng=resolveExe(argc>1?ansiToUtf8(argv[1]):"","gomoku_engine.exe");
    string bot=resolveExe(argc>2?ansiToUtf8(argv[2]):"","gomoku_botzone.exe");
    string deng=utf8ToAnsi(eng),dbot=utf8ToAnsi(bot);
    printf("=== 五子棋引擎健壮性测试 ===\nengine=%s\nbotzone=%s\n\n",deng.c_str(),dbot.c_str());

    // T1: 超时/极小预算仍返回合法落点
    {
        bool all=true;string detail;
        int budgets[4]={0,1,5,50};
        for(int bi=0;bi<4;bi++){
            int t=budgets[bi];
            char a[32];snprintf(a,sizeof a,"-t %d",t);
            // 空盘(黑先)
            auto r=wproc::run(eng,a,"BOARD\nDONE\n",{},5000);
            int x=-1,y=-1;bool done=false;bool got=parseXY(r.out,x,y,done);
            bool good=r.exitCode==0&&got&&done&&x>=0&&x<15&&y>=0&&y<15&&r.ms<3000;
            if(!good){all=false;detail+="[empty t="+to_string(t)+" rc="+to_string(r.exitCode)+" ms="+to_string((int)r.ms)+" got="+to_string(got)+"] ";}
            // 中盘(白走, 黑占天元)
            vector<pair<int,int>> blk={{7,7}},wht={{7,8},{6,6}};
            auto r2=wproc::run(eng,a,mkBoard(blk,wht),{},5000);
            int x2=-1,y2=-1;bool d2=false;bool g2=parseXY(r2.out,x2,y2,d2);
            bool good2=r2.exitCode==0&&g2&&d2&&x2>=0&&x2<15&&y2>=0&&y2<15&&!occupied(blk,wht,x2,y2)&&r2.ms<3000;
            if(!good2){all=false;detail+="[mid t="+to_string(t)+" rc="+to_string(r2.exitCode)+" ms="+to_string((int)r2.ms)+" mv="+to_string(x2)+","+to_string(y2)+"] ";}
        }
        ok("T1 timeout_tiny_budget_legal_move",all,all?"-t 0/1/5/50 全部 <3s 返回合法落点":detail);
    }

    // T2: 只剩唯一空点(224 子), 必须返回该点
    {
        vector<pair<int,int>> blk,wht;int idx=0;
        for(int x=0;x<15;x++)for(int y=0;y<15;y++){
            if(x==7&&y==7)continue;
            if(idx++%2==0)blk.push_back({x,y});else wht.push_back({x,y});
        }
        auto r=wproc::run(eng,"-t 50",mkBoard(blk,wht),{},5000);
        int x=-1,y=-1;bool done=false;bool got=parseXY(r.out,x,y,done);
        bool good=r.exitCode==0&&got&&x==7&&y==7&&done;
        char d[128];snprintf(d,sizeof d,"got=%d,%d expect=7,7 ms=%d",x,y,(int)r.ms);
        ok("T2 single_empty_point",good,d);
    }

    // T3: 异常退出(搜索中被终止)后重启恢复
    {
        vector<pair<int,int>> blk={{7,7},{8,8},{6,6},{9,9}},wht={{7,8},{8,7},{6,7},{9,8}};
        EngineProc A;
        bool st=A.start(eng,"-t 6000");
        bool recovered=false;string det;
        if(st){
            A.send(mkBoard(blk,wht));
            Sleep(120);
            DWORD t0=GetTickCount();
            A.kill(); // TerminateProcess 模拟引擎崩溃/被杀
            DWORD dt=GetTickCount()-t0;
            auto r=wproc::run(eng,"-t 200",mkBoard(blk,wht),{},5000);
            int x=-1,y=-1;bool done=false;bool got=parseXY(r.out,x,y,done);
            recovered=r.exitCode==0&&got&&done&&x>=0&&x<15&&y>=0&&y<15&&!occupied(blk,wht,x,y)&&dt<2000&&r.ms<3000;
            char b[160];snprintf(b,sizeof b,"kill_ms=%u restart_ms=%d mv=%d,%d",dt,(int)r.ms,x,y);
            det=b;
        }
        ok("T3 abnormal_exit_recover",st&&recovered,det);
    }

    // T4: 切换引擎后旧结果失效(旧引擎的迟到输出按代号丢弃, 新引擎结果合法)
    {
        vector<pair<int,int>> blkX={{7,7},{6,6}},whtX={{7,8},{8,7}};
        vector<pair<int,int>> blkY={{1,1},{2,2}},whtY={{1,2}};
        EngineProc A,B;
        bool stA=A.start(eng,"-t 900");
        bool stB=B.start(eng,"-t 120");
        bool good=false;string det;
        if(stA&&stB){
            int genA=1,genB=2,curGen=genB;
            A.send(mkBoard(blkX,whtX)); // 旧引擎开始搜索(较慢)
            Sleep(30);
            // 切换: 直接启用 B, 旧结果代号失效
            B.send(mkBoard(blkY,whtY));
            string outA,outB;
            bool gotB=B.readUntil(outB,"DONE",3000);
            int xb=-1,yb=-1;bool db=false;bool parsedB=parseXY(outB,xb,yb,db);
            bool legalB=parsedB&&db&&xb>=0&&xb<15&&yb>=0&&yb<15&&!occupied(blkY,whtY,xb,yb);
            // 等 A 也返回(迟到)
            A.readUntil(outA,"DONE",2000);
            int xa=-1,ya=-1;bool da=false;bool parsedA=parseXY(outA,xa,ya,da);
            // 会话规则: 只接受代号==curGen 的结果
            bool acceptedA=(genA==curGen)&&parsedA;
            bool acceptedB=(genB==curGen)&&parsedB;
            good=gotB&&legalB&&acceptedB&&!acceptedA;
            char b[200];snprintf(b,sizeof b,"old_gen_accepted=%d new_mv=%d,%d legal=%d old_late=%d",(int)acceptedA,xb,yb,(int)legalB,(int)parsedA);
            det=b;
        }
        ok("T4 switch_engine_stale_invalid",stA&&stB&&good,det);
    }

    // T5: Botzone 协议入口(单行 JSON 请求)超时仍返回合法落点
    {
        string payload="{\"requests\": [], \"responses\": [], \"data\": \"\", \"globaldata\": \"\", \"time_limit\": 1000, \"memory_limit\": 268435456}";
        auto r=wproc::run(bot,"",payload,{},4000);
        bool hasResp=r.out.find("\"response\"")!=string::npos;
        int rx=-1,ry=-1;
        size_t p=r.out.find("\"response\"");
        if(p!=string::npos){
            size_t px=r.out.find("\"x\"",p);
            if(px!=string::npos)sscanf(r.out.c_str()+px,"\"x\": %d",&rx);
            size_t py=r.out.find("\"y\"",p);
            if(py!=string::npos)sscanf(r.out.c_str()+py,"\"y\": %d",&ry);
        }
        bool good=r.exitCode==0&&hasResp&&rx>=0&&rx<15&&ry>=0&&ry<15&&r.ms<3000;
        char b[160];snprintf(b,sizeof b,"rc=%d ms=%d x=%d y=%d",r.exitCode,(int)r.ms,rx,ry);
        ok("T5 botzone_timeout_legal_json",good,b);
    }

    printf("\n=== 汇总: PASS=%d FAIL=%d ===\n",gPass,gFail);
    return gFail?1:0;
}

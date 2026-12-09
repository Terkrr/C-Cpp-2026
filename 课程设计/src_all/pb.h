#ifndef PB_H
#define PB_H
#include<bits/stdc++.h>
using namespace std;
//pbrain 协议客户端:把外部引擎(Gomocup 系,.exe)当黑盒对手
//流程:启动 -> START 15 + INFO -> 每步重发全盘 BOARD/DONE/END -> 读回 x,y
//注意:坐标是 0..14(外部引擎口径),本项目内部是 1..15,调用方负责 +1 转换
struct PbEngine{
	void*pi;      //PROCESS_INFORMATION*
	void*hi;      //子进程 stdin 写端
	void*ho;      //子进程 stdout 读端
	int sz;       //棋盘尺寸
	long long ms; //每步思考时间
	bool ok;
};
//启动外部引擎;exe 为绝对或相对路径,workdir 为工作目录(模型文件所在处)
//返回 0=成功,-1=CreateProcess失败
int pbStart(PbEngine&e,const string&exe,const string&workdir,int size,int turnMs,int thread);
//按当前棋盘(bd,1..N)请求一步;返回 x*100+y 用内部坐标(1..15),0=失败超时
int pbThink(PbEngine&e,int timeoutMs);
//按落子顺序维护棋谱(BOARD 协议要求顺序); 每次新局先 Clear
void pbHistClear();
void pbHistPush(int m);
//发 QUIT 并结束进程
void pbStop(PbEngine&e);
//最近一次 pbThink 期间引擎自报的 INFO EVAL / WINRATE(万分比)
int pbLastEval();
int pbLastWin();
#endif

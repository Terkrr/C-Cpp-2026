#ifndef NNUE_H
#define NNUE_H
#include"board.h"
//2026-12-10: Rapfi 架构 NNUE(mix6/basic-nostm/L=11) 推理, 只抄构架不抄代码
//权重格式: pytorch-nnue-trainer 导出的 .bin (header 20B + desc + map[4*3^11][48] + 标量)
bool nnueLoad(const char*path);      //载入权重, 成功返回 true(幂等)
bool nnueReady();                    //权重是否已载入
bool nnueOn();                       //环境变量 NNUE=1 时启用(默认关, 不影响原行为)
void nnueSetEnabled(int on);         //2026-12-18: 运行时强制开/关(-1=回到环境变量), 供GUI切换
void nnuePause(int on);               //2026-12-19: 暂停/恢复累加器更新(VCF/VCT不读评估, 省掉68MB表随机访问)
extern int gNnueLoadMs;              //载入耗时(毫秒), 诊断用
//stm 视角的 (win,lose,draw) 概率; 未载入返回 false
bool nnueValue(int stm,double out3[3]);
//stm 视角的评估分(与手工评估同量纲, 正=对 stm 有利)
int nnueEval(int stm);
//根节点 policy 头打分(每格一个值, 仅用于着法排序); 成功返回 true
bool nnuePolicyRoot(int stm,float out[]);
//---- 增量累加器 ----
void nnueReset(int stm);          //以当前棋盘重建两套累加器(搜索开始/棋盘跳变时调用)
void nnueUpdate(int x,int y,int color,int isPut);     //棋盘已改变(落子或撤子)后调用, 两套视角一起刷新
int  nnueEvalAcc(int stm);        //用累加器快速取评估分
bool nnueValueAcc(int stm,double out3[3]);
//调试: 导出 48 通道特征(按 4 方向平均并过激活后), out[c*225+idx]
void nnueFeature(int stm,short*out);
//调试: 导出 48 通道原始特征(单方向 d), 用于和 PyTorch 逐通道比对
void nnueFeatureDir(int stm,int d,short*out);
//调试: value 三输出(softmax 前)
bool nnueValueRaw(int stm,float out3[3]);
struct NnuePauseGuard{ NnuePauseGuard(){nnuePause(1);} ~NnuePauseGuard(){nnuePause(0);} }; //2026-12-19: RAII暂停NNUE累加器更新
#endif

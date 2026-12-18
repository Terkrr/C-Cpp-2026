#ifndef OPENING_H
#define OPENING_H
#include"board.h"
#include<string>
//自验证强制杀开局库:Zobrist hash -> 黑方应手+验证分
//库文件纯文本:每行 "<hash> <move> <score>",#开头注释
//黑方走子前查询,命中直接走;未命中回退引擎搜索(此时库只是加速器,不背锅)
//入库条件(由生成器保证):该着法经引擎(VCF/VCT/alpha-beta)验证为有杀或分数>=阈值
struct OpeningBook{
	unsigned long long z[26][26][3]; //Zobrist随机表[点][色]
	void initZob();
	unsigned long long hashBoard()const; //当前局面hash(与行棋方无关,只看子)
	int query(int&score)const; //查库:命中返回move(编码x*100+y)并出参score,否则0
	void add(unsigned long long h,int mv,int score); //加条目(后加覆盖先加)
	bool load(const string&path);
	bool save(const string&path)const;
	//加载"着法序列"文本库(每行一条路线,"x,y x,y ..." 1-based坐标)。
	//对每条路线的每个前缀建立 hash->下一手, 同前缀多着法时取出现次数最多者。
	//append=true 时与已有条目合并, 且【已有条目优先】(先加载的库权重更高),
	//用于"黑必胜定式库优先, 连珠开局树补充"的分层加载。
	bool loadSequences(const string&path,bool append=false);
	int size()const{return (int)tb.size();}
	vector<pair<unsigned long long,pair<int,int> > >tb; //hash->(move,score)
};
extern OpeningBook OB;
#endif

#include<bits/stdc++.h>
using namespace std;
#include"opening.h"

OpeningBook OB;

void OpeningBook::initZob(){ //固定种子,保证不同进程/不同次运行生成同一张表(库文件可复现)
	mt19937_64 rng(20261025ULL);
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)for(int c=1;c<=2;c++)
		z[x][y][c]=rng();
}

unsigned long long OpeningBook::hashBoard()const{
	unsigned long long h=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(bd[x][y])h^=z[x][y][bd[x][y]];
	return h;
}

int OpeningBook::query(int&score)const{
	unsigned long long h=hashBoard();
	//tb按hash有序(load/add后保持),二分查找
	int lo=0,hi=(int)tb.size()-1;
	while(lo<=hi){
		int mid=(lo+hi)/2;
		if(tb[mid].first==h){score=tb[mid].second.second;return tb[mid].second.first;}
		if(tb[mid].first<h)lo=mid+1;else hi=mid-1;
	}
	return 0;
}

void OpeningBook::add(unsigned long long h,int mv,int score){
	//覆盖旧值:找同hash替换,否则插入保持有序
	int lo=0,hi=(int)tb.size()-1;
	while(lo<=hi){
		int mid=(lo+hi)/2;
		if(tb[mid].first==h){tb[mid].second=make_pair(mv,score);return;}
		if(tb[mid].first<h)lo=mid+1;else hi=mid-1;
	}
	tb.insert(tb.begin()+lo,make_pair(h,make_pair(mv,score)));
}

bool OpeningBook::load(const string&path){
	ifstream fin(path.c_str());
	if(!fin)return 0;
	tb.clear();
	string line;
	while(getline(fin,line)){
		if(line.empty()||line[0]=='#')continue;
		istringstream ss(line);
		unsigned long long h;int mv,sc;
		if(ss>>h>>mv>>sc)tb.push_back(make_pair(h,make_pair(mv,sc)));
	}
	sort(tb.begin(),tb.end()); //统一按hash排序
	return 1;
}

bool OpeningBook::save(const string&path)const{
	ofstream fout(path.c_str());
	if(!fout)return 0;
	fout<<"# self-verified forced-kill opening book\n";
	fout<<"# format: <zobrist> <move(x*100+y)> <engine_score>\n";
	for(int i=0;i<(int)tb.size();i++)
		fout<<tb[i].first<<" "<<tb[i].second.first<<" "<<tb[i].second.second<<"\n";
	return 1;
}

//加载着法序列文本库:每行一条完整路线, "x,y x,y ..." (1-based)
//对每个前缀 p 记录其后继着法, 同前缀出现多个后继时按频次取最多者。
//hash 用增量 XOR 维护: 本类的 hashBoard 只做纯异或, 与落子顺序无关, 所以可以边走边算。
bool OpeningBook::loadSequences(const string&path,bool append){
	ifstream fin(path.c_str());
	if(!fin)return 0;
	initZob();
	//append 模式: 先记下已有局面, 新库只有在该局面【不存在】时才补充
	set<unsigned long long> exist;
	if(append)for(size_t i=0;i<tb.size();i++)exist.insert(tb[i].first);
	map<unsigned long long,map<int,int> >acc; //hash -> (move -> 次数)
	string line;int nSeq=0;
	while(getline(fin,line)){
		if(line.empty()||line[0]=='#')continue;
		vector<pair<int,int> >seq;
		istringstream ss(line);
		string tok;
		while(ss>>tok){
			int x=0,y=0;
			if(sscanf(tok.c_str(),"%d,%d",&x,&y)!=2)continue;
			if(x<1||x>N||y<1||y>N)continue;
			seq.push_back(make_pair(x,y));
		}
		if(seq.size()<2)continue;
		nSeq++;
		unsigned long long h=0;
		for(int i=0;i<(int)seq.size();i++){
			int x=seq[i].first,y=seq[i].second;
			int c=(i%2)+1; //序列第 0 手是黑, 交替
			//本前缀局面下的"下一手"入库(最后一手没有下一手,跳过)
			if(i+1<(int)seq.size()){
				int nx=seq[i+1].first,ny=seq[i+1].second;
				acc[h][nx*100+ny]++;
			}
			h^=z[x][y][c];
		}
	}
	if(!append)tb.clear();
	for(map<unsigned long long,map<int,int> >::iterator it=acc.begin();it!=acc.end();++it){
		if(append&&exist.count(it->first))continue; //已有(更可信的)条目优先
		int bestMv=0,bestCnt=-1;
		for(map<int,int>::iterator j=it->second.begin();j!=it->second.end();++j)
			if(j->second>bestCnt){bestCnt=j->second;bestMv=j->first;}
		tb.push_back(make_pair(it->first,make_pair(bestMv,bestCnt)));
	}
	sort(tb.begin(),tb.end());
	cerr<<"[book] "<<path<<" 路线 "<<nSeq<<" 条 -> "<<tb.size()<<" 个局面"<<(append?" (合并)":"")<<endl;
	return 1;
}

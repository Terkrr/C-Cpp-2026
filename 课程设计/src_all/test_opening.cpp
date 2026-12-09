#include<bits/stdc++.h>
using namespace std;
#include"opening.h"

int fails=0;
#define CHK(c) do{ if(!(c)){ printf("FAIL line %d: %s\n",__LINE__,#c); fails++; } }while(0)

int main(){
	OB.initZob();

	//1. Zobrist确定性+增量性:落子hash=h_prev^z[点][色]
	clr();
	unsigned long long h0=OB.hashBoard();
	put(8,8); //黑落天元(put后pl翻,没关系,hash只看子)
	unsigned long long h1=OB.hashBoard();
	CHK(h1==h0^OB.z[8][8][1]);
	put(9,9); //白
	unsigned long long h2=OB.hashBoard();
	CHK(h2==h1^OB.z[9][9][2]);
	//再算一次必须一致(确定性)
	CHK(OB.hashBoard()==h2);
	//不同局面不同hash
	clr();put(7,7);
	CHK(OB.hashBoard()!=h1);

	//2. 存取往返:add->save->load->query
	OB.tb.clear();
	OB.add(h2,807,12345);   //(8,7)分数12345
	OB.add(h1,606,999);     //(6,6)
	OB.add(h2,509,777);     //同hash覆盖:应变成(5,9)777
	CHK(OB.save("ob_test.txt"));
	OpeningBook OB2;
	OB2.initZob();
	CHK(OB2.load("ob_test.txt"));
	CHK(OB2.size()==2);
	int sc=-1;
	//重建h2局面查
	clr();put(8,8);put(9,9);
	int mv=OB2.query(sc);
	CHK(mv==509&&sc==777);      //覆盖生效
	clr();put(8,8);
	mv=OB2.query(sc);
	CHK(mv==606&&sc==999);
	//未命中返回0
	clr();put(1,1);
	CHK(OB2.query(sc)==0);

	//3. 大量条目二分查找压力(1000条随机hash)
	OB.tb.clear();
	mt19937_64 rng(42);
	set<unsigned long long>hs;
	while(hs.size()<1000)hs.insert(rng());
	int i=0;
	for(set<unsigned long long>::iterator it=hs.begin();it!=hs.end();++it,++i)
		OB.add(*it,800+i%100,1000+i);
	CHK(OB.size()==1000);
	for(set<unsigned long long>::iterator it=hs.begin();it!=hs.end();++it){
		int s;int m=OB.query(s);
		//query是按当前棋盘算的,随机hash查不中;直接验证tb有序+可二分
	}
	//有序性
	bool sorted=1;
	for(int k=1;k<(int)OB.tb.size();k++)if(OB.tb[k-1].first>OB.tb[k].first)sorted=0;
	CHK(sorted);
	//全部可被lower_bound找到(等价query内部逻辑)
	for(int k=0;k<1000;k+=97){
		unsigned long long h=OB.tb[k].first;
		int pos=lower_bound(OB.tb.begin(),OB.tb.end(),make_pair(h,make_pair(0,0)))-OB.tb.begin();
		CHK(OB.tb[pos].first==h);
	}

	if(!fails)printf("opening: ALL PASS\n");
	return fails?1:0;
}

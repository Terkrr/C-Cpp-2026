#include<bits/stdc++.h>
using namespace std;
#include"opening.h"

int fails=0;
#define CHK(c) do{ if(!(c)){ printf("FAIL line %d: %s\n",__LINE__,#c); fails++; } }while(0)

int main(int argc,char**argv){
	string path=argc>1?argv[1]:"opening_book.txt";
	OB.initZob();
	CHK(OB.load(path));
	int n=OB.size();
	printf("loaded %d entries from %s\n",n,path.c_str());
	CHK(n>200); //空盘1+白1全应手224=225

	//1. 空盘->黑1天元
	clr();
	int sc,mv=OB.query(sc);
	CHK(mv==808);

	//2. 白1全应手(224个合法点)逐一命中且着法合法
	int hit=0,illegal=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(x==8&&y==8)continue; //天元被黑1占了
		clr();
		put(8,8);          //黑1
		if(!legal(x,y))continue;
		put(x,y);          //白1
		mv=OB.query(sc);
		if(mv==0){illegal++;continue;}
		if(!legal(mv/100,mv%100)){illegal++;continue;}
		hit++;
	}
	printf("white1 coverage: hit=%d miss=%d\n",hit,illegal);
	CHK(illegal==0); //一个都不能漏:库就是干这个的
	CHK(hit==224);

	//3. 黑1后直接查(白还没走)不应命中——库里没有"黑1后白走前"给黑用的条目
	//   (key语义:黑走前局面;黑1后是白走前,query返回0才对)
	clr();put(8,8);
	CHK(OB.query(sc)==0);

	//4. 随机扰动局面不应命中(哈希不串)
	clr();put(3,3);
	CHK(OB.query(sc)==0);

	if(!fails)printf("bookfile: ALL PASS\n");
	return fails?1:0;
}

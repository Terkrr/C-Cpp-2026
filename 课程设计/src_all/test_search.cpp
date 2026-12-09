#include<bits/stdc++.h>
using namespace std;
#include"search.h"
#include"vcf.h"
#define CHK(e) do{if(!(e)){printf("FAIL line %d: %s\n",__LINE__,#e);return 1;}}while(0)
int main(){
	int sc,mv;
	//1. 黑活四直接胜:(8,4)或(8,9)成五
	clr();bd[8][5]=bd[8][6]=bd[8][7]=bd[8][8]=1;
	mv=searchBest(4,200000,3000,sc);
	printf("t1 mv=%d score=%d\n",mv,sc);
	CHK(sc>=WINV-15&&(mv==804||mv==809));
	//2. 白冲四必堵:白(8,4-7),黑(8,3)堵左,黑须下(8,8)
	clr();bd[8][3]=1;bd[8][4]=bd[8][5]=bd[8][6]=bd[8][7]=2;
	mv=searchBest(4,200000,3000,sc);
	printf("t2 mv=%d score=%d\n",mv,sc);
	CHK(mv==808);
	//3. 黑双三:竖(6,8)(7,8)+横(8,6)(8,7),下(8,8)双三杀
	clr();bd[6][8]=bd[7][8]=1;bd[8][6]=bd[8][7]=1;
	mv=searchBest(6,300000,3000,sc);
	printf("t3 mv=%d score=%d\n",mv,sc);
	CHK(mv==808&&sc>=WINV-15);
	//4. VCF长链:测试1局面,第一手应803
	clr();
	bd[8][4]=bd[8][5]=bd[8][6]=1;bd[8][7]=2;
	bd[10][10]=bd[10][11]=bd[10][12]=1;bd[10][13]=2;
	bd[9][7]=bd[10][7]=bd[11][7]=1;
	bd[12][8]=bd[12][10]=1;
	mv=searchBest(6,400000,5000,sc);
	printf("t4 mv=%d score=%d\n",mv,sc);
	CHK(sc>=WINV-15); //搜索判定必胜
	//验证该着法确实在VCF杀路上:落子后黑仍有连续冲四杀
	put(mv/100,mv%100);
	int mv2;
	CHK(vcfWin(1,mv2));
	bd[mv/100][mv%100]=0;pl=1;
	//5. 速度:双方均势中局(仅活二),迭代加深到dep=8,打印节点数与耗时
	clr();
	bd[7][7]=1;bd[8][7]=2;bd[7][8]=1;bd[8][8]=2;bd[6][6]=1;bd[9][9]=2;
	clock_t st=clock();
	mv=searchBest(8,3000000,10000,sc);
	double ms=(double)(clock()-st)*1000/CLOCKS_PER_SEC;
	printf("t5 mv=%d score=%d nodes=%lld time=%.0fms\n",mv,sc,sNodes,ms);
	CHK(mv>0&&mv/100>=1&&mv/100<=N&&mv%100>=1&&mv%100<=N);
	printf("search: ALL PASS\n");
	return 0;
}

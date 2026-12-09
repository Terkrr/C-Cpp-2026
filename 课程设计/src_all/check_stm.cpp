#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"threat.h"
#include"eval.h"
//2026-11-04: verify evalStm(base) == evaluate() and evalStm is antisymmetric
int main(){
	srand(12345);
	for(int t=0;t<400;t++){
		clr();
		int n=rand()%26;
		for(int i=0;i<n;i++){
			int x=1+rand()%N,y=1+rand()%N;
			if(!bd[x][y])bd[x][y]=1+(i&1);
		}
		evRebuild();
		int a=evaluate(0),b=evalStm(1,0),c=evalStm(2,0);
		if(a!=b||b!=-c){
			printf("MISMATCH t=%d eval=%d stm1=%d stm2=%d\n",t,a,b,c);
			return 1;
		}
		if(!evSelfCheck()){
			printf("EVCHK FAIL t=%d\n",t);
			return 1;
		}
	}
	printf("ALL EQ OK (400 random positions)\n");
	return 0;
}

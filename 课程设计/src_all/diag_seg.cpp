#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"threat.h"
#include"eval.h"
//probe: stdin "x,y,c" (0-based), print static scores
int main(){
	int x,y,c;
	while(scanf("%d,%d,%d",&x,&y,&c)==3){
		if(x<0||x>=N||y<0||y>=N)continue;
		bd[x+1][y+1]=c;
	}
	syncBBox();
	evRebuild();
	printf("%d %d\n",evalStm(1,0),evaluate(0));
	return 0;
}

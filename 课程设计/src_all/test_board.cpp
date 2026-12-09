#include<bits/stdc++.h>
#include"board.h"
int main(){
	clr();
	for(int i=5;i<=9;i++)bd[8][i]=1;
	assert(win(8,9)&&win(8,5)); //横五,线两端都算
	clr();
	for(int i=3;i<=7;i++)bd[i][8]=1;
	assert(win(5,8)); //竖五
	clr();
	for(int i=5;i<=9;i++)bd[i][i]=1;
	assert(win(7,7)); //斜五
	clr();
	for(int i=3;i<=8;i++)bd[1][i]=1;
	assert(win(1,6)&&win(1,3)); //长连六,两端都算
	clr();
	for(int i=5;i<=8;i++)bd[8][i]=1;
	assert(!win(8,8)); //四子不赢
	clr();
	bd[8][5]=bd[8][6]=bd[8][8]=bd[8][9]=bd[8][10]=1;
	assert(!win(8,8)); //空断点不赢
	clr();
	bd[8][5]=bd[8][6]=bd[8][7]=bd[8][8]=1;bd[8][9]=2;
	assert(!win(8,8)&&!win(8,5)); //异色打断不赢
	clr();
	assert(legal(8,8)&&!legal(0,1)&&!legal(16,1));
	put(8,8);assert(bd[8][8]==1&&pl==2);
	put(8,9);assert(bd[8][9]==2&&pl==1);
	puts("board: ALL PASS");
}

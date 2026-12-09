#include<bits/stdc++.h>
using namespace std;
#include"threat.h"
int main(){
	clr();
	bd[8][6]=bd[8][7]=1;
	assert(pointType(8,8,1)==T_O3&&pointType(8,5,1)==T_O3); //活三,两头都算
	clr();
	bd[8][4]=2;bd[8][5]=bd[8][6]=bd[8][7]=1;
	assert(pointType(8,8,1)==T_F4); //左被堵,冲四
	clr();
	bd[8][5]=bd[8][6]=bd[8][7]=1;
	assert(pointType(8,8,1)==T_O4&&pointType(8,4,1)==T_O4); //活四,两头都算
	clr();
	bd[8][5]=1;bd[8][7]=1;
	assert(pointType(8,6,1)==T_O3); //跳活三
	clr();
	bd[8][5]=bd[8][6]=1;bd[8][8]=1;
	assert(pointType(8,7,1)==T_O4); //跳补活四
	clr();
	bd[8][5]=bd[8][6]=1;bd[8][8]=2;
	assert(pointType(8,7,1)==T_S3); //眠三
	clr();
	bd[8][5]=bd[8][6]=bd[8][7]=bd[8][8]=1;
	assert(pointType(8,9,1)==T_FIVE); //成五
	clr();
	bd[8][7]=bd[8][9]=1;bd[7][8]=bd[9][8]=1;
	assert(doubleType(8,8,1)==1); //双三
	clr();
	bd[8][5]=bd[8][6]=bd[8][7]=1;bd[5][8]=bd[6][8]=bd[7][8]=1;
	assert(doubleType(8,8,1)==2); //双四
	clr();
	bd[8][6]=bd[8][7]=2;
	assert(pointType(8,8,2)==T_O3); //白棋同样工作
	clr();
	assert(pointType(1,1,1)==T_NONE); //空盘无威胁
	clr();
	bd[8][5]=bd[8][6]=bd[8][7]=1; //五+活四+活三混合,查生成与排序
	bd[3][3]=bd[3][4]=bd[3][5]=bd[3][6]=1;
	bd[12][12]=bd[12][13]=1;
	vector<pair<int,int> >v;
	genThreats(1,T_O3,v);
	assert(v.size()==6);
	assert(v[0].first==T_FIVE&&v[1].first==T_FIVE);
	assert(v[2].first==T_O4&&v[3].first==T_O4);
	assert(v[4].first==T_O3&&v[5].first==T_O3);
	puts("threat: ALL PASS");
}

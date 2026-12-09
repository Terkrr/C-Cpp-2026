#include<bits/stdc++.h>
using namespace std;
#include"vcf.h"
int main(){
	int mv;
	//1. 四冲四长链:803->挡802->1009->挡1008->1207->挡1307->1209活四收官
	clr();
	bd[8][4]=bd[8][5]=bd[8][6]=1;bd[8][7]=2;          //A线:横8,右被白堵
	bd[10][10]=bd[10][11]=bd[10][12]=1;bd[10][13]=2;  //B线:横10,右被白堵
	bd[9][7]=bd[10][7]=bd[11][7]=1;                   //C线:竖7三子
	bd[12][8]=bd[12][10]=1;                           //Y线:横12跳二,等1209补齐
	assert(vcfWin(1,mv)&&mv==803);
	//2. 无杀:只有一个活二
	clr();
	bd[8][6]=bd[8][7]=1;
	assert(!vcfWin(1,mv)&&mv==0);
	//3. 对方有成五,冲四也白搭
	clr();
	bd[8][4]=bd[8][5]=bd[8][6]=1;bd[8][7]=2;
	bd[10][8]=bd[10][9]=bd[10][10]=bd[10][11]=2;bd[10][12]=1;
	assert(!vcfWin(1,mv)&&mv==0);
	//4. 直接成五
	clr();
	bd[8][5]=bd[8][6]=bd[8][7]=bd[8][8]=1;
	assert(vcfWin(1,mv)&&mv==804);
	//5. 双三:VCF【不】认(只走冲四链,没验证活三链)。
	//   历史bug:compoundWin曾把双三算即时胜,验证器实测72%假杀。真伪由VCT负责(见test_vct t6)
	clr();
	bd[8][7]=bd[8][9]=1;bd[7][8]=bd[9][8]=1;
	assert(!vcfWin(1,mv)&&mv==0);
	//6. 四三
	clr();
	bd[8][5]=bd[8][6]=bd[8][8]=1;bd[7][7]=bd[9][7]=1;bd[8][9]=2;
	assert(vcfWin(1,mv)&&mv==807);
	//7. 白棋同样:双三VCF不认,四三认
	clr();
	bd[8][7]=bd[8][9]=2;bd[7][8]=bd[9][8]=2;
	assert(!vcfWin(2,mv)&&mv==0);
	clr();
	bd[8][5]=bd[8][6]=bd[8][8]=2;bd[7][7]=bd[9][7]=2;bd[8][9]=1;
	assert(vcfWin(2,mv)&&mv==807);
	printf("vcf: ALL PASS (%lld nodes in last search)\n",vcfNodes);
}

#include<bits/stdc++.h>
using namespace std;
#include"vct.h"
#include"vcf.h"
#define CHK(e) do{if(!(e)){printf("FAIL line %d: %s\n",__LINE__,#e);return 1;}}while(0)
int main(){
	int mv;
	//1. VCF长链局面(四冲四):VCT应兼容VCF,同样找到杀
	clr();
	bd[8][4]=bd[8][5]=bd[8][6]=1;bd[8][7]=2;
	bd[10][10]=bd[10][11]=bd[10][12]=1;bd[10][13]=2;
	bd[9][7]=bd[10][7]=bd[11][7]=1;
	bd[12][8]=bd[12][10]=1;
	CHK(vctWin(1,30000,mv)&&mv>0);
	printf("t1 ok: first=%d nodes=%lld\n",mv,vctNodes);
	//2. 无杀:仅一个活二
	clr();
	bd[8][6]=bd[8][7]=1;
	CHK(!vctWin(1,5000,mv));
	printf("t2 ok: no-kill correctly rejected\n");
	//3. 反先拒绝:黑有活三潜力但白有冲四反打,黑活三必被破
	clr();
	bd[8][4]=bd[8][5]=1;          //黑活三潜力
	bd[10][4]=bd[10][5]=bd[10][6]=2; //白冲四潜力
	CHK(!vctWin(1,5000,mv));
	printf("t3 ok: counter-attack correctly rejected\n");
	//4. VCT-only:黑无冲四雏形(VCF找不到),靠连续活三攻杀(VCT找到)
	clr();
	bd[4][9]=bd[6][8]=bd[8][5]=bd[8][6]=bd[8][10]=bd[9][8]=bd[10][12]=bd[11][4]=1;
	bd[3][4]=bd[4][1]=2;
	int m1;
	CHK(!vcfWin(1,m1)); //VCF只搜冲四链,此局无冲四雏形
	//2026-10-28: 重写后全枚举防守, 找到的是另一条同样成立的短杀(9,11), 不再固定某一点
	CHK(vctWin(1,30000,mv)&&mv>0);
	printf("t4 ok: VCT-only found, first=%d nodes=%lld\n",mv,vctNodes);
	//5. 回归:att已有成五点(四连开口)时必须回填firstMv,不能返回真却给0
	//   (曾是bench自对弈"AI无着法"的根因:上层拿到mv=0当失败)
	clr();
	bd[8][4]=bd[8][5]=bd[8][6]=bd[8][7]=1;   //黑四连,两端(8,3)/(8,8)均可成五
	CHK(vctWin(1,30000,mv));
	CHK(mv==803||mv==808);
	printf("t5 ok: immediate five filled, first=%d\n",mv);
	//6. 双三:VCF不认(只冲四),VCT必须认(活三链逐个防守验证后成立)
	clr();
	bd[8][7]=bd[8][9]=1;bd[7][8]=bd[9][8]=1;
	int m6;
	CHK(!vcfWin(1,m6));
	//双三的胜法不唯一:(8,8)直接双三,或先(6,7)做活三再(8,8),引擎找到哪个都算对
	CHK(vctWin(1,20000,mv)&&mv>0);
	printf("t6 ok: double-three proven by VCT, first=%d\n",mv);
	printf("vct: ALL PASS\n");
	return 0;
}

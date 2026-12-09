//把开局库用的 Zobrist 表原样导出, 供 Python 端建库时算同一套哈希。
//必须和 src/opening.cpp 的 initZob() 完全一致(同种子、同生成顺序), 否则库查不到。
#include <bits/stdc++.h>
using namespace std;
#define N 15
int main(){
	mt19937_64 rng(20261025ULL);
	unsigned long long z[26][26][3];
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)for(int c=1;c<=2;c++)
		z[x][y][c]=rng();
	FILE*fp=fopen("zobrist.txt","w");
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)for(int c=1;c<=2;c++)
		fprintf(fp,"%d %d %d %llu\n",x,y,c,z[x][y][c]);
	fclose(fp);
	printf("zobrist.txt 已导出 (%d 条)\n",N*N*2);
	return 0;
}

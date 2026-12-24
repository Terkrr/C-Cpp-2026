#ifndef BOARD_H
#define BOARD_H
const int N=15; //棋盘边长,老师要围棋盘改这一处就行
extern int bd[25][25]; //0空 1黑 2白,坐标1..N
extern int pl;
extern int gLastMove; //当前行棋方 1黑 2白
extern int dx[4],dy[4]; //四个方向:横 竖 撇 捺
extern int bx0,bx1,by0,by1; //所有棋子的包围框(空盘时 bx0>bx1)
bool legal(int x,int y);
void put(int x,int y);
void clr();
bool win(int x,int y); //(x,y)刚落子,是否连五(含长连)
//重算包围框:外层代码可能直接改bd(如库生成器),搜索入口调用一次即可
void syncBBox();
//取扫描范围=包围框外扩pad,并夹到棋盘内。
//全盘225点扫描曾占每节点开销的七成,局部化后同时间能多搜1-2层。
inline void scanRange(int&x0,int&x1,int&y0,int&y1,int pad){
	if(bx0>bx1){x0=1;x1=N;y0=1;y1=N;return;} //空盘:全盘
	x0=bx0-pad<1?1:bx0-pad;  x1=bx1+pad>N?N:bx1+pad;
	y0=by0-pad<1?1:by0-pad;  y1=by1+pad>N?N:by1+pad;
}
#endif

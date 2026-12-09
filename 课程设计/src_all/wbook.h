#ifndef WBOOK_H
#define WBOOK_H
#include"board.h"
#include<vector>
//白方反库:黑库里每条记录是"黑方走子前局面 -> 黑方应手+引擎分"。
//白方落子后轮到黑走,此时 hashBoard() 恰好就是黑库的 key。
//所以白方可以事先枚举候选,落子->查库:命中且分数高 => 这步直接送黑进已知必胜线,剔除。
//这只用查表,几乎零开销,是白方档案里性价比最高的一层。
struct AntiBookStat{
	int cand;    //候选点数
	int banned;  //因命中黑库高分局被剔除的点数
	int bestSc;  //最终选中点的反库分
};
extern AntiBookStat antiStat;
#endif

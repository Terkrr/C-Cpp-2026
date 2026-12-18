#include<bits/stdc++.h>
using namespace std;

//代表把n个圆盘从a搬到c的操作函数
inline void hanoi(int n,char a,char b,char c){
	if(n<=0) return;
	hanoi(n-1,a,c,b);//n-1 a->b
	cout<<a<<" -> "<<c<<'\n';//1 a->c
	hanoi(n-1,b,a,c);//n-1 b->c
}
int main(){
	ios::sync_with_stdio(false);
	cin.tie(0);

	//题目说64个但2^64-1步根本打不完 还是输n吧
	int n;
	cout<<"请输入圆盘数量(1-25): ";
	if(!(cin>>n)){
		cout<<"输入无效,请输入一个整数\n";
		return 1;
	}
	if(n<1||n>25){
		cout<<"圆盘数量需为1到25之间的整数\n";
		return 1;
	}
	hanoi(n,'A','B','C');
	return 0;
}

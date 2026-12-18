#include<bits/stdc++.h>
using namespace std;

const int N=1000;
int isprime[N+5],prime[N+5],cnt;
//欧拉线性筛
inline void init(){
	for(int i=2;i<=N;i++) isprime[i]=1;
	for(int i=2;i<=N;i++){
		if(isprime[i]) prime[++cnt]=i;
		for(int j=1;j<=cnt&&prime[j]*i<=N;j++){
			isprime[prime[j]*i]=0;
			if(i%prime[j]==0) break;
		}
	}
}
int main(){
	ios::sync_with_stdio(false);
	cin.tie(0);
	//换成高精度时钟 把输出也算进时间里
	auto start=chrono::steady_clock::now();
	init();
	for(int i=1;i<=cnt;i++) cout<<prime[i]<<(i==cnt?'\n':' ');
	cout.flush();
	auto finish=chrono::steady_clock::now();

	double ms=chrono::duration<double,milli>(finish-start).count();
	cout<<fixed<<setprecision(3)<<"总计算时间: "<<ms<<" ms (共 "<<cnt<<" 个素数)\n";
	return 0;
}

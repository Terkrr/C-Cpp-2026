#include<bits/stdc++.h>
#define ll long long
//Miller-Rabin 用七个合适质数确保了一定范围内的绝对正确性 避免随机性
//复杂度7logn 支持1e18级别
using namespace std;
ll base[7]={2,325,9375,28178,450775,9780504,1795265022};
ll fpow(ll a,ll b,ll mod){
	ll s=1;
	a%=mod;
	while(b){
		if(b&1) s=(__int128)s*a%mod;
		a=(__int128)a*a%mod;
		b>>=1;
	}
	return s;
}
bool check(ll x){
	//x<2和偶数单独处理
	if(x<2) return false;
	if(x==2||x==3) return true;
	if(x%2==0) return false;
	for(int i=0;i<7;i++){
		ll a=base[i]%x;
		if(!a) continue;
		ll d=x-1;
		int s=0;
		while(!(d&1)) d>>=1,s++;
		ll t=fpow(a,d,x);
		if(t==1||t==x-1) continue;
		bool ok=false;
		for(int r=1;r<s;r++){
			t=(__int128)t*t%x;
			if(t==x-1){ ok=true; break; }
		}
		if(!ok) return false;
	}
	return true;
}
int main(){
	ll x;
	cout<<"请输入一个正整数: ";
	if(!(cin>>x)){
		cout<<"输入无效,请输入一个整数\n";
		return 1;
	}
	//输入负数以前会死循环 这里先拦住
	if(x<1){
		cout<<x<<" 不是正整数\n";
		return 1;
	}
	if(check(x)) cout<<x<<" is a prime\n";
	else cout<<x<<" isn't a prime\n";
	return 0;
}

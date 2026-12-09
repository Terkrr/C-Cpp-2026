#include <bits/stdc++.h>
#include <x86intrin.h>
using namespace std;
int main(){
	unsigned long long a=__rdtsc();
	auto t0=chrono::steady_clock::now();
	volatile double s=0; for(long long i=0;i<300000000;i++) s+=i*0.5;
	unsigned long long b=__rdtsc();
	double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-t0).count();
	printf("TSC %.2f GHz  (%.0f ms, %llu ticks)\n",(b-a)/(ms/1000.0)/1e9,ms,b-a);
	return 0;
}

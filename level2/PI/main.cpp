#include<bits/stdc++.h>
using namespace std;
//Machin公式 pi=16*atan(1/5)-4*atan(1/239)
//取峰值内存 Windows用psapi Linux读VmHWM
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
typedef BOOL (WINAPI *PGPMI)(HANDLE,PPROCESS_MEMORY_COUNTERS,DWORD);
long long peakMemoryKB(){
    HMODULE h=LoadLibraryA("psapi.dll");
    if(h){
        PGPMI f=(PGPMI)(void*)GetProcAddress(h,"GetProcessMemoryInfo");
        if(f){
            PROCESS_MEMORY_COUNTERS pmc;
            memset(&pmc,0,sizeof(pmc));
            pmc.cb=sizeof(pmc);
            if(f(GetCurrentProcess(),&pmc,sizeof(pmc))){
                FreeLibrary(h);
                return (long long)pmc.PeakWorkingSetSize/1024;
            }
        }
        FreeLibrary(h);
    }
    return -1;
}
#else
long long peakMemoryKB(){
    ifstream fin("/proc/self/status");
    string line;
    while(getline(fin,line)){
        if(line.compare(0,6,"VmHWM:")==0){
            long long v=0;
            stringstream ss(line.substr(6));
            ss>>v;
            return v;
        }
    }
    return -1;
}
#endif
//大整数按1e9进制存 低位在前
const uint32_t BASE=1000000000u;
struct Big{
    vector<uint32_t> a;
    void trim(){
        while(!a.empty()&&a.back()==0) a.pop_back();
    }
    bool isZero() const{ return a.empty(); }
    static Big pow10(int n){
        Big r;
        int limbs=n/9,rem=n%9;
        r.a.assign(limbs+1,0);
        uint32_t p=1;
        for(int i=0;i<rem;i++) p*=10;
        r.a[limbs]=p;
        return r;
    }
    void divSmall(uint32_t d){
        uint64_t rem=0;
        for(int i=(int)a.size()-1;i>=0;i--){
            uint64_t cur=rem*BASE+a[i];
            a[i]=(uint32_t)(cur/d);
            rem=cur%d;
        }
        trim();
    }
    void mulSmall(uint32_t m){
        uint64_t carry=0;
        for(int i=0;i<(int)a.size();i++){
            uint64_t cur=(uint64_t)a[i]*m+carry;
            a[i]=(uint32_t)(cur%BASE);
            carry=cur/BASE;
        }
        while(carry){
            a.push_back((uint32_t)(carry%BASE));
            carry/=BASE;
        }
        trim();
    }
    void add(const Big &b){
        size_t n=max(a.size(),b.a.size());
        a.resize(n,0);
        uint64_t carry=0;
        for(size_t i=0;i<n;i++){
            uint64_t cur=(uint64_t)a[i]+(i<b.a.size()?b.a[i]:0)+carry;
            a[i]=(uint32_t)(cur%BASE);
            carry=cur/BASE;
        }
        if(carry) a.push_back((uint32_t)carry);
    }
    void sub(const Big &b){
        int64_t borrow=0;
        for(size_t i=0;i<a.size();i++){
            int64_t cur=(int64_t)a[i]-(i<b.a.size()?(int64_t)b.a[i]:0)-borrow;
            if(cur<0){ cur+=BASE; borrow=1; }
            else borrow=0;
            a[i]=(uint32_t)cur;
        }
        trim();
    }
    string str() const{
        if(a.empty()) return "0";
        string s=to_string(a.back());
        char buf[16];
        for(int i=(int)a.size()-2;i>=0;i--){
            sprintf(buf,"%09u",a[i]);
            s+=buf;
        }
        return s;
    }
};
//算atan(1/x) 放大10^S倍
Big arctanInv(uint32_t x,int S){
    Big one=Big::pow10(S);
    Big term=one;
    term.divSmall(x);
    Big sum=term;
    uint32_t xx=x*x;
    for(int n=1;;n++){
        term.divSmall(xx);
        if(term.isZero()) break;
        Big t=term;
        t.divSmall((uint32_t)(2*n+1));
        if(t.isZero()) continue;
        if(n&1) sum.sub(t);
        else sum.add(t);
    }
    return sum;
}
int main(){
    ios::sync_with_stdio(false);
    cin.tie(0);
    const int DIGITS=10050;//输出多少位小数
    const int GUARD=60;//保护位
    const int S=DIGITS+GUARD;
    auto st=chrono::steady_clock::now();
    Big A=arctanInv(5,S);
    A.mulSmall(16);
    Big B=arctanInv(239,S);
    B.mulSmall(4);
    A.sub(B);
    string s=A.str();
    string pi;
    if((int)s.size()>=S+1){
        pi=s.substr(0,s.size()-S)+"."+s.substr(s.size()-S,DIGITS);
    }else{
        pi="0."+string(S-s.size(),'0')+s;
        pi=pi.substr(0,DIGITS+2);
    }
    cout<<pi<<"\n";
    cout.flush();
    auto en=chrono::steady_clock::now();
    double ms=chrono::duration<double,milli>(en-st).count();
    cout<<"小数位数: "<<DIGITS<<"\n";
    cout<<fixed<<setprecision(3)<<"总时间: "<<ms<<"ms\n";
    long long mem=peakMemoryKB();
    if(mem>=0) cout<<"内存峰值: "<<mem<<" KB\n";
    else cout<<"内存峰值: 获取失败\n";
    return 0;
}

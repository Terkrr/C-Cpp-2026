#include<bits/stdc++.h>
//功能3 普通模板实现的安全数组
using namespace std;

template<typename T>
class SafeArray{
	int n;
	T* a;
	void check(int i) const{
		if(i<0||i>=n){
			throw out_of_range("下标越界! index="+to_string(i)+", 合法范围0~"+to_string(n-1));
		}
	}
public:
	//长度不能是负数
	explicit SafeArray(int len=0){
		if(len<0) throw invalid_argument("数组长度不能为负数!");
		n=len;
		a=new T[n]();
	}
	//必须深拷贝 不然两个对象析构同一个数组就炸了
	SafeArray(const SafeArray& other):n(other.n),a(new T[other.n]){
		for(int i=0;i<n;i++) a[i]=other.a[i];
	}
	SafeArray& operator=(const SafeArray& other){
		if(this!=&other){
			SafeArray tmp(other);
			swap(n,tmp.n);
			swap(a,tmp.a);
		}
		return *this;
	}
	//移动 指针直接拿过来
	SafeArray(SafeArray&& other) noexcept:n(other.n),a(other.a){
		other.n=0;
		other.a=0;
	}
	SafeArray& operator=(SafeArray&& other) noexcept{
		if(this!=&other){
			delete[] a;
			n=other.n;
			a=other.a;
			other.n=0;
			other.a=0;
		}
		return *this;
	}
	~SafeArray(){
		delete[] a;
	}
	int size() const{ return n; }
	bool empty() const{ return n==0; }
	//功能2 重载下标 顺便查越界
	T& operator[](int i){
		check(i);
		return a[i];
	}
	//const对象也要能读
	const T& operator[](int i) const{
		check(i);
		return a[i];
	}
};
int main(){
	try{
		SafeArray<int> a(5);
		for(int i=0;i<a.size();i++) a[i]=i;
		int sum=0;
		for(int i=0;i<a.size();i++) sum+=a[i];
		cout<<sum<<'\n';//测试数组基本功能
		SafeArray<double> b(3);//功能3 换类型也能用
		b[0]=1.5;b[1]=2.5;b[2]=3.5;
		cout<<b[0]<<' '<<b[1]<<' '<<b[2]<<'\n';
		SafeArray<int> c(a);
		c[0]=100;
		cout<<"原数组a[0]="<<a[0]<<"  副本c[0]="<<c[0]<<'\n';
		const SafeArray<int>& ra=a;
		cout<<"const数组读a[1]="<<ra[1]<<'\n';
		cout<<"测试越界\n";
		//读 写 负数下标和负长度都试一下
		try{ cout<<a[10]<<'\n'; }catch(const out_of_range& e){ cout<<"读到越界: "<<e.what()<<'\n'; }
		try{ a[10]=100; }catch(const out_of_range& e){ cout<<"写到越界: "<<e.what()<<'\n'; }
		try{ cout<<a[-1]<<'\n'; }catch(const out_of_range& e){ cout<<"负数下标: "<<e.what()<<'\n'; }
		try{ SafeArray<int> bad(-3); }catch(const invalid_argument& e){ cout<<"负长度: "<<e.what()<<'\n'; }
	}catch(const exception& e){
		cout<<"出错了: "<<e.what()<<'\n';
	}
	return 0;
}

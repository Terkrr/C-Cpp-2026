#include<bits/stdc++.h>
using namespace std;

//虚析构不写的话 delete 基类指针会漏掉子类部分
struct Animal{
	virtual void shout() const=0;
	virtual ~Animal(){}
};
struct Dog:Animal{
	void shout() const override{ cout<<"汪汪\n"; }
};
struct Cat:Animal{
	void shout() const override{ cout<<"喵喵\n"; }
};
struct Duck:Animal{
	void shout() const override{ cout<<"嘎嘎\n"; }
};
struct Human:Animal{
	void shout() const override{ cout<<"啊~\n"; }
};
//功能二 不改Zoo直接加新动物
struct Bird:Animal{
	void shout() const override{ cout<<"叽叽\n"; }
};
struct WolfDog:Dog{
	void shout() const override{ cout<<"嗷呜\n"; }
};
struct Zoo{
	//用vector存 析构统一delete
	vector<Animal*> a;
	Zoo(){}
	~Zoo(){
		for(size_t i=0;i<a.size();i++) delete a[i];
	}
	Zoo(const Zoo&)=delete;
	Zoo& operator=(const Zoo&)=delete;
	//传空指针就不加
	bool add(Animal* p){
		if(!p) return false;
		a.push_back(p);
		return true;
	}
	//挨个叫一遍
	void Call() const{
		for(size_t i=0;i<a.size();i++) a[i]->shout();
	}
	int size() const{ return (int)a.size(); }
};
int main(){
	Zoo z;
	z.add(new Dog());
	z.add(new Cat());
	z.add(new Duck());
	z.add(new Human());//开个玩笑
	z.Call();
	cout<<"\n\n";
	z.add(new Bird());
	z.add(new WolfDog());
	z.Call();
	cout<<"园里共有 "<<z.size()<<" 只动物\n";
	return 0;
}

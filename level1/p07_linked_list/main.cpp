#include<bits/stdc++.h>
using namespace std;
struct Node{
	int val;
	Node* nxt;
	//建个节点 指针顺手置空
	Node(int v,Node* p=0):val(v),nxt(p){}
};
Node* head=0;
inline void showcase(){
	Node* p=head;
	while(p){
		cout<<p->val<<" ";
		p=p->nxt;
	}
	cout<<'\n';
}
//反转链表
inline void Reverse(){
	Node* pre=0;
	Node* p=head;
	while(p){
		Node* nxt=p->nxt;
		p->nxt=pre;
		pre=p;
		p=nxt;
	}
	head=pre;
}

inline int Find(int skip){
	if(skip<0) skip=0;
	Node* p=head;
	int cnt=0;
	while(p){
		cnt++;
		if(cnt>skip&&p->val==5) return cnt;
		p=p->nxt;
	}
	return -1;
}
//释放掉 免得泄漏
inline void freeList(){
	while(head){
		Node* p=head->nxt;
		delete head;
		head=p;
	}
}
int main(){
	int a[10]={1,3,1,4,5,2,1,5,2,1};
	Node* tail=0;
	for(int i=1;i<=10;i++){
		Node* p=new Node(a[i-1]);
		if(!head) head=p;
		else tail->nxt=p;
		tail=p;
	}
	showcase();
	Reverse();
	showcase();
	int p1=Find(0);
	if(p1==-1) cout<<"没有5!\n";
	else{
		cout<<"第一个5的位置: "<<p1<<'\n';
		int p2=Find(p1);
		if(p2==-1) cout<<"没有下一个5!\n";
		else cout<<"下一个5的位置: "<<p2<<'\n';
	}
	freeList();
	return 0;
}

#include<bits/stdc++.h>
using namespace std;
template<typename K,typename V>
class SkipList{
    static const int MAXL=16;
    struct Node{
        K key;
        V val;
        vector<Node*> nx;
        Node(K k,V v,int lv):key(k),val(v),nx(lv,0){}
    };
    Node* head;
    int level;
    int cnt;
    mt19937 rng;
    //rand决定层数
    inline int randLevel(){
        int lv=1;
        while(lv<MAXL&&(rng()&1)) lv++;
        return lv;
    }
    //析构时全释放
    inline void freeAll(){
        Node* p=head;
        while(p){
            Node* q=(p->nx.empty()?0:p->nx[0]);
            if(p!=head) delete p;
            p=q;
        }
        delete head;
    }
public:
    explicit SkipList(unsigned seed=2026):level(1),cnt(0),rng(seed){
        head=new Node(K(),V(),MAXL);
        for(int i=0;i<MAXL;i++) head->nx[i]=0;
    }
    ~SkipList(){ freeAll(); }
    SkipList(const SkipList&)=delete;
    SkipList& operator=(const SkipList&)=delete;
    bool empty() const{ return cnt==0; }
    int size() const{ return cnt; }

    //查找
    bool find(const K &key,V &out) const{
        Node* cur=head;
        for(int i=MAXL-1;i>=0;i--){
            while(cur->nx[i]&&cur->nx[i]->key<key) cur=cur->nx[i];
        }
        cur=cur->nx[0];
        if(cur&&cur->key==key){ out=cur->val; return true; }
        return false;
    }
    //插入 key有了就改值
    void insert(const K &key,const V &val){
        vector<Node*> pre(MAXL,0);
        Node* cur=head;
        for(int i=MAXL-1;i>=0;i--){
            while(cur->nx[i]&&cur->nx[i]->key<key) cur=cur->nx[i];
            pre[i]=cur;
        }
        Node* p=cur->nx[0];
        if(p&&p->key==key){ p->val=val; return; }
        int lv=randLevel();
        Node* nd=new Node(key,val,lv);
        for(int i=0;i<lv;i++){
            nd->nx[i]=pre[i]->nx[i];
            pre[i]->nx[i]=nd;
        }
        if(lv>level) level=lv;
        cnt++;
    }
    //删除
    bool erase(const K &key){
        vector<Node*> pre(MAXL,0);
        Node* cur=head;
        for(int i=MAXL-1;i>=0;i--){
            while(cur->nx[i]&&cur->nx[i]->key<key) cur=cur->nx[i];
            pre[i]=cur;
        }
        Node* p=cur->nx[0];
        if(!p||p->key!=key) return false;
        int lv=(int)p->nx.size();
        for(int i=0;i<lv;i++) pre[i]->nx[i]=p->nx[i];
        delete p;
        while(level>1&&head->nx[level-1]==0) level--;
        cnt--;
        return true;
    }
    void clear(){
        Node* p=head->nx[0];
        while(p){
            Node* q=p->nx[0];
            delete p;
            p=q;
        }
        for(int i=0;i<MAXL;i++) head->nx[i]=0;
        level=1;
        cnt=0;
    }
    //按层打出来
    void print() const{
        cout<<"跳表结构(共 "<<cnt<<" 个节点, "<<level<<" 层):\n";
        for(int i=level-1;i>=0;i--){
            cout<<"L"<<i<<": head";
            Node* cur=head->nx[i];
            while(cur){
                cout<<" -> "<<cur->key;
                cur=cur->nx[i];
            }
            cout<<" -> NULL\n";
        }
    }
};
int main(){
    SkipList<int,string> st;

    //插一组成绩试试
    int keys[]={5,12,3,8,20,1,15,9,7,18,2,11};
    string vals[]={"C","C++","Java","Python","Go","HTML","MySQL","Linux","Git","算法","数据结构","计网"};
    for(int i=0;i<12;i++){
        st.insert(keys[i],vals[i]);
        cout<<"插入 "<<keys[i]<<" -> "<<vals[i]<<'\n';
    }
    cout<<'\n';
    st.print();
    cout<<"\n当前节点数: "<<st.size()<<", 是否为空: "<<(st.empty()?"是":"否")<<'\n';
    string out;
    int qs[]={7,100,18};
    for(int i=0;i<3;i++){
        if(st.find(qs[i],out)) cout<<"查找 "<<qs[i]<<": 找到了 -> "<<out<<'\n';
        else cout<<"查找 "<<qs[i]<<": 不存在\n";
    }
    cout<<"\n删除 5: "<<(st.erase(5)?"成功":"失败")<<'\n';
    cout<<"删除 100: "<<(st.erase(100)?"成功":"失败")<<'\n';
    cout<<"删除后再查 5: "<<(st.find(5,out)?"还在":"已删除")<<'\n';
    cout<<'\n';
    st.print();
    st.clear();
    cout<<"\n清空后节点数: "<<st.size()<<", 是否为空: "<<(st.empty()?"是":"否")<<'\n';
    return 0;
}

#include<bits/stdc++.h>
using namespace std;
const int MAXN=1005;
struct Node{
	string id;
	int num;
}item[MAXN];
int cnt;
//型号里可能有空格 从最后一个空格切开
inline bool splitLine(const string &line,string &id,int &num){
	size_t r=line.find_last_not_of(" \t\r\n");
	if(r==string::npos) return false;
	size_t l=line.find_first_not_of(" \t");
	if(l==string::npos) return false;
	size_t p=line.rfind(' ',r);
	if(p==string::npos||p<l) return false;
	id=line.substr(l,p-l);
	while(!id.empty()&&(id[id.size()-1]==' '||id[id.size()-1]=='\t')) id.erase(id.size()-1);
	if(id.empty()) return false;
	string tail=line.substr(p+1,r-p);
	for(size_t i=0;i<tail.size();i++) if(tail[i]<'0'||tail[i]>'9') return false;
	stringstream ss(tail);
	if(!(ss>>num)||num<=0) return false;
	return true;
}
//文件里一行就是 型号 数量
inline void load(){
	ifstream fin("inventory.txt");
	if(!fin) return;
	string line;
	while(getline(fin,line)){
		string id; int num;
		if(!splitLine(line,id,num)) continue;
		if(cnt>=MAXN-1) break;
		int same=-1;
		for(int i=1;i<=cnt;i++) if(item[i].id==id){ same=i; break; }
		if(same!=-1){
			if(num>INT_MAX-item[same].num) item[same].num=INT_MAX;
			else item[same].num+=num;
		}else{ item[++cnt].id=id; item[cnt].num=num; }
	}
	fin.close();
}
inline void save(){
	ofstream fout("inventory.txt");
	if(!fout){ cout<<"保存失败! 无法写入 inventory.txt\n"; return; }
	for(int i=1;i<=cnt;i++) fout<<item[i].id<<" "<<item[i].num<<'\n';
	fout.close();
}
inline void showcase(){
	if(!cnt) cout<<"\n仓库为空\n";
	for(int i=1;i<=cnt;i++){
		cout<<item[i].id<<"  数量:"<<item[i].num<<'\n';
	}
}
//读整行再切 免得型号被空格拆开
inline bool readIdNum(string &id,int &num){
	string line;
	if(!getline(cin,line)){
		cout<<"\n没有读到输入\n";
		return false;
	}
	if(!splitLine(line,id,num)){
		cout<<"\n输入无效! 请按 \"型号 数量\" 输入,数量必须是正整数\n";
		return false;
	}
	return true;
}
inline void add(){
	string id;
	int num;
	cout<<"请输入入库的型号和数量 (如: emerald 64): ";
	if(!readIdNum(id,num)) return;
	for(int i=1;i<=cnt;i++){
		if(item[i].id==id){
			if(num>INT_MAX-item[i].num){ cout<<"\n数量太大,加不进去\n"; return; }
			item[i].num+=num;
			cout<<"\nok!\n"<<item[i].num<<'\n';
			return;
		}
	}
	if(cnt>=MAXN-1){ cout<<"\n仓库种类已满,放不下新型号了\n"; return; }
	item[++cnt].id=id;
	item[cnt].num=num;
	cout<<"\nok!\n"<<num<<'\n';
}
inline void del(){
	string id;
	int num;
	cout<<"请输入出库的型号和数量 (如: A001 5): ";
	if(!readIdNum(id,num)) return;
	for(int i=1;i<=cnt;i++){
		if(item[i].id==id){
			if(item[i].num<num){
				cout<<"error! 库存不足,只有 "<<item[i].num<<" 个\n";
			}else{
				item[i].num-=num;
				cout<<"ok! 型号 "<<id<<" 剩余数量: "<<item[i].num<<'\n';
				//卖完了就删掉这条
				if(item[i].num==0){
					for(int j=i;j<cnt;j++) item[j]=item[j+1];
					cnt--;
				}
			}
			return;
		}
	}
	cout<<"error! "<<id<<"不存在!\n";
}
int main(){
	load();
	int op;
	while(true){
		cout<<"1. 显示存货列表\n";
		cout<<"2. 入库\n";
		cout<<"3. 出库\n";
		cout<<"4. 退出程序\n";
		cout<<"请输入选项 (1-4): ";
		if(!(cin>>op)){
			//EOF就直接存盘退出
			if(cin.eof()){ save(); break; }
			cin.clear();
			string tmp;
			getline(cin,tmp);
			cout<<"error! 请输入1-4之间的数字\n";
			continue;
		}
		cin.ignore(numeric_limits<streamsize>::max(),'\n');
		if(op==1) showcase();
		else if(op==2) add();
		else if(op==3) del();
		else if(op==4){ save(); break; }
		else if(op==12418){//Minecraft唱片彩蛋
			string id="Totem of Undying";
			int num=64;
			int f=0;
			for(int i=1;i<=cnt;i++){
				if(item[i].id==id){
					if(num<=INT_MAX-item[i].num) item[i].num+=num;
					f=1;
					break;
				}
			}
			if(!f&&cnt<MAXN-1){
				item[++cnt].id=id;
				item[cnt].num=num;
			}
			cout<<"触发彩蛋!恭喜获得不死图腾*64!!!\n";
		}
		else cout<<"error!\n";
	}
	return 0;
}

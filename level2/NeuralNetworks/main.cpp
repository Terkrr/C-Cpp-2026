#include<bits/stdc++.h>
//8*8点阵画数字 再训练个网络认它
using namespace std;

const int IN=64,HID=32,OUT=10;
const int TRAIN_PER=60;
const int TEST_PER=10;
const int NTRAIN=OUT*TRAIN_PER;
const int NTEST=OUT*TEST_PER;
struct Sample{
    double x[IN];
    int y;
};

//0~9的点阵
const char* basePat[10][8]={
    {".#####..","#.....#.","#.....#.","#.....#.","#.....#.","#.....#.","#.....#.",".#####.."},
    {"...#....","..##....","...#....","...#....","...#....","...#....","...#....",".######."},
    {".#####..","#.....#.","......#.",".....#..","....#...","...#....","..#.....","#######."},
    {".#####..","#.....#.","......#.","...###..","......#.","......#.","#.....#.",".#####.."},
    {".....#..","....##..","...#.#..","..#..#..",".#...#..","#######.",".....#..",".....#.."},
    {"#######.","#.......","#.......","######..","......#.","......#.","#.....#.",".#####.."},
    {"..####..",".#......","#.......","######..","#.....#.","#.....#.","#.....#.",".#####.."},
    {"#######.","......#.",".....#..","....#...","...#....","...#....","...#....","...#...."},
    {".#####..","#.....#.","#.....#.",".#####..","#.....#.","#.....#.","#.....#.",".#####.."},
    {".#####..","#.....#.","#.....#.","#.....#.",".######.","......#.",".....#..",".####..."}
};

//随机平移+翻几个像素 模拟手写
inline void makeSample(int d,mt19937 &rng,Sample &s){
    int g[8][8]={0},t[8][8]={0};
    for(int r=0;r<8;r++) for(int c=0;c<8;c++) g[r][c]=(basePat[d][r][c]=='#');
    int dx=0,dy=0;
    if(rng()%100<45) dx=(int)(rng()%3)-1;
    if(rng()%100<45) dy=(int)(rng()%3)-1;
    for(int r=0;r<8;r++) for(int c=0;c<8;c++){
        if(!g[r][c]) continue;
        int nr=r+dx,nc=c+dy;
        if(nr>=0&&nr<8&&nc>=0&&nc<8) t[nr][nc]=1;
    }
    for(int r=0;r<8;r++) for(int c=0;c<8;c++){
        if(rng()%1000<20) t[r][c]^=1;
        s.x[r*8+c]=t[r][c];
    }
    s.y=d;
}
inline void drawPattern(const double x[IN],const char* title){
    cout<<title<<'\n';
    for(int r=0;r<8;r++){
        for(int c=0;c<8;c++) cout<<(x[r*8+c]>0.5?'#':'.');
        cout<<'\n';
    }
}
//64-32-10 三层 自己写反向传播
struct Net{
    double w1[HID][IN],b1[HID];
    double w2[OUT][HID],b2[OUT];
    double mw1[HID][IN],mb1[HID],mw2[OUT][HID],mb2[OUT];
    mt19937 rng;
    explicit Net(unsigned seed):rng(seed){
        uniform_real_distribution<double> u(-0.4,0.4);
        for(int j=0;j<HID;j++){
            for(int i=0;i<IN;i++) w1[j][i]=u(rng);
            b1[j]=0;
            mb1[j]=0;
        }
        for(int k=0;k<OUT;k++){
            for(int j=0;j<HID;j++) w2[k][j]=u(rng);
            b2[k]=0;
            mb2[k]=0;
        }
        memset(mw1,0,sizeof(mw1));
        memset(mw2,0,sizeof(mw2));
    }
    static inline double sigmoid(double z){ return 1.0/(1.0+exp(-z)); }
    void forward(const double x[IN],double h[HID],double p[OUT]) const{
        for(int j=0;j<HID;j++){
            double z=b1[j];
            for(int i=0;i<IN;i++) z+=w1[j][i]*x[i];
            h[j]=sigmoid(z);
        }
        double mx=-1e18;
        for(int k=0;k<OUT;k++){
            double z=b2[k];
            for(int j=0;j<HID;j++) z+=w2[k][j]*h[j];
            p[k]=z;
            if(z>mx) mx=z;
        }
        double sum=0;
        for(int k=0;k<OUT;k++){ p[k]=exp(p[k]-mx); sum+=p[k]; }
        for(int k=0;k<OUT;k++) p[k]/=sum;
    }
    int predict(const double x[IN]) const{
        double h[HID],p[OUT];
        forward(x,h,p);
        int best=0;
        for(int k=1;k<OUT;k++) if(p[k]>p[best]) best=k;
        return best;
    }
    //更新一次权重
    void trainOne(const double x[IN],int y,double lr,double mom){
        double h[HID],p[OUT];
        forward(x,h,p);
        double d2[OUT],d1[HID];
        for(int k=0;k<OUT;k++) d2[k]=p[k]-(k==y?1.0:0.0);
        for(int j=0;j<HID;j++){
            double s=0;
            for(int k=0;k<OUT;k++) s+=w2[k][j]*d2[k];
            d1[j]=s*h[j]*(1-h[j]);
        }
        for(int k=0;k<OUT;k++){
            for(int j=0;j<HID;j++){
                mw2[k][j]=mom*mw2[k][j]+lr*d2[k]*h[j];
                w2[k][j]-=mw2[k][j];
            }
            mb2[k]=mom*mb2[k]+lr*d2[k];
            b2[k]-=mb2[k];
        }
        for(int j=0;j<HID;j++){
            for(int i=0;i<IN;i++){
                mw1[j][i]=mom*mw1[j][i]+lr*d1[j]*x[i];
                w1[j][i]-=mw1[j][i];
            }
            mb1[j]=mom*mb1[j]+lr*d1[j];
            b1[j]-=mb1[j];
        }
    }
};
int main(){
    ios::sync_with_stdio(false);
    cin.tie(0);
    cout<<"8*8点阵的0~9:\n\n";
    for(int start=0;start<10;start+=5){
        for(int d=start;d<start+5;d++){
            char title[20];
            sprintf(title,"数字 %d     ",d);
            cout<<title;
        }
        cout<<'\n';
        for(int r=0;r<8;r++){
            for(int d=start;d<start+5;d++){
                cout<<basePat[d][r]<<"  ";
            }
            cout<<'\n';
        }
        cout<<'\n';
    }
    mt19937 rng(2026);
    Sample train[NTRAIN],test[NTEST];
    for(int d=0;d<OUT;d++){
        for(int i=0;i<TRAIN_PER;i++) makeSample(d,rng,train[d*TRAIN_PER+i]);
        for(int i=0;i<TEST_PER;i++) makeSample(d,rng,test[d*TEST_PER+i]);
    }
    cout<<"开始训练 64-32-10\n";
    cout<<"训练样本 "<<NTRAIN<<" 个 测试样本 "<<NTEST<<" 个\n";
    Net net(2026);
    vector<int> order(NTRAIN);
    for(int i=0;i<NTRAIN;i++) order[i]=i;
    auto st=chrono::steady_clock::now();
    const int EPOCH=250;
    for(int ep=1;ep<=EPOCH;ep++){
        shuffle(order.begin(),order.end(),rng);
        for(int t=0;t<NTRAIN;t++) net.trainOne(train[order[t]].x,train[order[t]].y,0.05,0.7);
        if(ep%50==0||ep==1){//隔50轮看一下
            int ok=0;
            double loss=0;
            for(int t=0;t<NTRAIN;t++){
                double h[HID],p[OUT];
                net.forward(train[t].x,h,p);
                if(net.predict(train[t].x)==train[t].y) ok++;
                loss-=log(max(p[train[t].y],1e-12));
            }
            cout<<"第"<<ep<<"轮 训练集 "<<ok<<"/"<<NTRAIN
                <<" ("<<fixed<<setprecision(2)<<100.0*ok/NTRAIN<<"%) loss "
                <<setprecision(4)<<loss/NTRAIN<<"\n";
        }
    }
    auto en=chrono::steady_clock::now();
    double ms=chrono::duration<double,milli>(en-st).count();
    cout<<"\n训练完了 用时 "<<fixed<<setprecision(1)<<ms<<" ms\n\n";
    cout<<"测试集结果:\n";
    int ok=0;
    for(int t=0;t<NTEST;t++){
        int pred=net.predict(test[t].x);
        if(pred==test[t].y) ok++;
    }
    cout<<"对了 "<<ok<<"/"<<NTEST<<" ("<<setprecision(2)<<100.0*ok/NTEST<<"%)\n\n";
    cout<<"挑4个看看:\n";
    int picks[4]={0*TEST_PER+0,3*TEST_PER+1,6*TEST_PER+2,9*TEST_PER+3};
    for(int k=0;k<4;k++){
        int t=picks[k];
        int pred=net.predict(test[t].x);
        char title[64];
        sprintf(title,"真实: %d  识别: %d",test[t].y,pred);
        drawPattern(test[t].x,title);
        cout<<'\n';
    }
    cout<<"\n每个数字的情况:\n";
    for(int d=0;d<10;d++){
        int good=0;
        for(int i=0;i<TEST_PER;i++){
            int t=d*TEST_PER+i;
            if(net.predict(test[t].x)==test[t].y) good++;
        }
        cout<<"数字 "<<d<<": "<<good<<"/"<<TEST_PER<<'\n';
    }
    return 0;
}

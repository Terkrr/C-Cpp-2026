#include<bits/stdc++.h>
using namespace std;
const int H=15,W=15;
const int GENE=60;
const int POP=100;
const int KEEP=20;
const int MAXGEN=800;
const double MAXMS=2000;
char maze[20][20];
int sx,sy,ex,ey;
int dx[4]={-1,1,0,0};
int dy[4]={0,0,-1,1};
int dis[20][20];
struct Ind{
    char p[GENE+1];//移动序列(基因)
    int w;//权值
    int x,y;
    int step;
}pop[POP+5];
const char* defaultMap[15]={
    "###############",
    "#P            #",
    "######### #   #",
    "#         #   #",
    "#  ###### #   #",
    "#  #    # #   #",
    "#  #  ### #   #",
    "#     #   #   #",
    "#  #  # # ### #",
    "#  #  # #   # #",
    "#  #  # ### # #",
    "#  #  #   # # #",
    "#  ########   #",
    "#         E   #",
    "###############"
};
//优先读map.txt 找不到就用内置那张
inline void load(){
    const char* paths[]={"map.txt","level2/GA/map.txt","../map.txt","../level2/GA/map.txt"};
    vector<string> lines;
    for(int t=0;t<4&&lines.empty();t++){
        ifstream fin(paths[t]);
        if(!fin) continue;
        string line;
        while(getline(fin,line)){
            if(!line.empty()&&line[line.size()-1]=='\r') line.erase(line.size()-1);
            if(!line.empty()) lines.push_back(line);
        }
        fin.close();
    }
    for(int i=1;i<=H;i++){
        for(int j=1;j<=W;j++){
            char c='#';
            if(!lines.empty()){
                if(i<=(int)lines.size()&&j<=(int)lines[i-1].size()) c=lines[i-1][j-1];
                else c=' ';
            }else{
                c=defaultMap[i-1][j-1];
            }
            maze[i][j]=c;
            if(c=='P') sx=i,sy=j;
            if(c=='E') ex=i,ey=j;
        }
    }
    for(int i=1;i<=H;i++){
        maze[i][1]=maze[i][W]='#';
        maze[1][i]=maze[H][i]='#';
    }
    maze[sx][sy]='P';
    maze[ex][ey]='E';
}
//先从出口BFS一遍 算出每个格子到出口的距离
inline bool bfs(){
    memset(dis,-1,sizeof(dis));
    queue<pair<int,int> > q;
    if(maze[sx][sy]=='#'||maze[ex][ey]=='#') return false;
    dis[ex][ey]=0;
    q.push(make_pair(ex,ey));
    while(!q.empty()){
        int X=q.front().first,Y=q.front().second;
        q.pop();
        for(int d=0;d<4;d++){
            int nx=X+dx[d],ny=Y+dy[d];
            if(nx<1||nx>H||ny<1||ny>W||maze[nx][ny]=='#'||dis[nx][ny]!=-1) continue;
            dis[nx][ny]=dis[X][Y]+1;
            q.push(make_pair(nx,ny));
        }
    }
    return dis[sx][sy]!=-1;
}
//按基因走一遍 算权值
inline void calc(Ind &a){
    int X=sx,Y=sy;
    int step=0;
    int best=dis[sx][sy];//基因走过的地方里离出口最近的
    for(int i=1;i<=GENE;i++){
        int d=a.p[i];
        int nx=X+dx[d],ny=Y+dy[d];
        if(nx<1||nx>H||ny<1||ny>W||maze[nx][ny]=='#') continue;
        X=nx,Y=ny;
        step++;
        if(dis[X][Y]!=-1&&dis[X][Y]<best) best=dis[X][Y];
        if(X==ex&&Y==ey) break;
    }
    a.x=X,a.y=Y,a.step=step;
    if(X==ex&&Y==ey) a.w=1000000-step*100+5000;
    else a.w=1000000-best*2000-step*10;
}
//副本 不动原地图
inline void draw(Ind &a){
    char out[20][20];
    for(int i=1;i<=H;i++) for(int j=1;j<=W;j++) out[i][j]=maze[i][j];
    int cx=sx,cy=sy;
    for(int i=1;i<=GENE;i++){
        int d=a.p[i];
        int nx=cx+dx[d],ny=cy+dy[d];
        if(nx<1||nx>H||ny<1||ny>W||maze[nx][ny]=='#') continue;
        cx=nx,cy=ny;
        if(cx==ex&&cy==ey) break;
        if(maze[cx][cy]!='P') out[cx][cy]='o';
    }
    for(int i=1;i<=H;i++){
        for(int j=1;j<=W;j++) cout<<out[i][j];
        cout<<'\n';
    }
}
int cmp(Ind x,Ind y){
    return x.w>y.w;
}
int main(){
    srand((unsigned)time(0));
    load();
    if(sx==0||sy==0||ex==0||ey==0){
        cout<<"地图里没有找到起点P或终点E!\n";
        return 0;
    }
    if(!bfs()){
        cout<<"起点到终点根本走不通,请检查地图!\n";
        return 0;
    }
    auto st=chrono::steady_clock::now();
    for(int i=1;i<=POP;i++){
        for(int j=1;j<=GENE;j++) pop[i].p[j]=rand()%4;
        calc(pop[i]);
    }
    int gen=0;
    for(int g=1;g<=MAXGEN;g++){
        for(int i=1;i<=POP;i++) calc(pop[i]);
        sort(pop+1,pop+POP+1,cmp);
        gen=g;
        //已经是最短路就停
        if(pop[1].x==ex&&pop[1].y==ey&&pop[1].step<=dis[sx][sy]) break;
        double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-st).count();
        if(ms>MAXMS) break;//超时也停
        //后80个由前面的精英杂交+变异产生
        for(int i=KEEP+1;i<=POP;i++){
            int a=rand()%KEEP+1,b=rand()%KEEP+1;
            int p=rand()%GENE+1;
            for(int k=1;k<p;k++) pop[i].p[k]=pop[a].p[k];
            for(int k=p;k<=GENE;k++) pop[i].p[k]=pop[b].p[k];
            if(rand()%100<20){
                int m=rand()%2+1;
                while(m--) pop[i].p[rand()%GENE+1]=rand()%4;
            }
            if(rand()%100<3){
                for(int k=1;k<=GENE;k++) pop[i].p[k]=rand()%4;
            }
        }
    }
    for(int i=1;i<=POP;i++) calc(pop[i]);
    sort(pop+1,pop+POP+1,cmp);
    auto en=chrono::steady_clock::now();
    draw(pop[1]);
    if(pop[1].x==ex&&pop[1].y==ey)
        cout<<"找到出口! 步数: "<<pop[1].step<<" (最短 "<<dis[sx][sy]<<")\n";
    else
        cout<<"没找到出口 还差 "<<dis[pop[1].x][pop[1].y]<<" 步\n";
    cout<<"迭代了 "<<gen<<" 代\n";
    double ms=chrono::duration<double,milli>(en-st).count();
    cout<<fixed<<setprecision(3)<<"耗时: "<<ms<<"ms\n";
    return 0;
}

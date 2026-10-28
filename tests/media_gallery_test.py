"""Run the actual ADV browser routes with host SD/WebServer stubs."""
from pathlib import Path
import os, subprocess
root=Path(__file__).resolve().parents[1]
text=(root/'firmware/adv/main.cpp').read_text()
routes=text[text.index('bool allowedPath('):text.index('void toggleServer(')]
listing=text[text.index('void listFiles('):text.index('void galleryReplace(',text.index('void listFiles('))]
fixture=r'''
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <functional>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>
struct String:std::string {
 using std::string::string; String()=default; String(const std::string& s):std::string(s){}
 bool startsWith(const char* s)const{return rfind(s,0)==0;}
 bool endsWith(const char* s)const{std::string t(s);return size()>=t.size()&&compare(size()-t.size(),t.size(),t)==0;}
 int indexOf(const char* s)const{auto p=find(s);return p==npos?-1:int(p);}
 int indexOf(char c,size_t from=0)const{auto p=find(c,from);return p==npos?-1:int(p);}
 int lastIndexOf(char c)const{auto p=rfind(c);return p==npos?-1:int(p);}
 String substring(size_t from)const{return substr(from);}
 String substring(size_t from,size_t to)const{return substr(from,to-from);}
 size_t length()const{return size();} int compareTo(const String& s)const{return compare(s);}
 void toLowerCase(){for(char& c:*this)c=std::tolower((unsigned char)c);}
 void replace(const char* a,const char* b){size_t i=0;while((i=find(a,i))!=npos){std::string::replace(i,std::char_traits<char>::length(a),b);i+=std::char_traits<char>::length(b);}}
};
struct Node{String name;bool directory=false;std::vector<std::shared_ptr<Node>> children;};
struct File {
 std::shared_ptr<Node> node;size_t next=0;
 explicit operator bool()const{return bool(node);} bool isDirectory()const{return node&&node->directory;}
 String name()const{return node?node->name:String();}
 File openNextFile(){if(!node||next==node->children.size())return {};return {node->children[next++]};}
 void close(){node.reset();}
};
struct SDClass {
 int opens=0;
 std::map<String,std::shared_ptr<Node>> files;
 File open(const String& s){++opens;auto i=files.find(s);return i==files.end()?File():File{i->second};}
 bool exists(const String& s){return files.count(s);}
 void directory(const char* path){files[path]=std::make_shared<Node>(Node{path,true,{}});}
 void add(const char* dir,const String& path,bool directory=false){auto f=std::make_shared<Node>(Node{path,directory,{}});files[path]=f;files[dir]->children.push_back(f);}
} SD;
constexpr size_t CONTENT_LENGTH_UNKNOWN=size_t(-1);
struct Server {
 unsigned requests=0;void noteRequest(const char*){++requests;}void noteFinished(){}
 bool connected=true;struct Client{bool live;bool connected(){return live;}};Client client(){return {connected};}
 std::map<String,std::function<void()>> handlers;bool authorized=true,challenged=false,chunked=false,finished=false;
 int status=0,contentCalls=0;size_t maxChunk=0;String type,body,argument,disposition,streamPath;
 void on(const char* path,std::function<void()> fn){handlers[path]=fn;}
 bool authenticate(const char*,const char*){return authorized;} void requestAuthentication(){challenged=true;}
 void setContentLength(size_t n){chunked=n==CONTENT_LENGTH_UNKNOWN;}
 void send(int code,const char* mime,const String& value){status=code;type=mime;body=value;}
 void sendContent(const String& s){assert(!finished);if(s.empty())finished=true;++contentCalls;maxChunk=std::max(maxChunk,s.size());body+=s;}
 String arg(const char*){return argument;}
 void sendHeader(const char*,const String& s){disposition=s;}
 void streamFile(File& f,const char* mime){status=200;type=mime;streamPath=f.name();}
 void get(const char* path,const String& arg=""){
  challenged=chunked=finished=false;status=contentCalls=0;maxChunk=0;type=body=disposition=streamPath="";argument=arg;handlers.at(path)();
 }
} server;
String serverPass="password",listedDirectory;
bool sdOK=true,galleryListDirty=true;int fileIndex=0;std::vector<String> files;void message(const char*){}
bool galleryManaged[200]{};File listDirectory;String listExtension;bool dirty=false,playRecordingAfterScan=false,recordOn=false;
int galleryPage=0;enum class Page {Gallery,Recorder};Page page=Page::Gallery;
struct {void cancel(){}}galleryReader;
void playFile(const String&){}
void galleryReplace(const String& id,const String& name){for(auto& p:files)if(p==id+"_ORIG.jpg"||p==id+"_FX.jpg")p=name;}
bool matchesCapture(const String& p,const String& id){return p==id||p==id+"_ORIG.jpg"||p==id+"_FX.jpg";}
String captureId(const String& p){return p.endsWith("_ORIG.jpg")?p.substring(0,p.length()-9):p.endsWith("_FX.jpg")?p.substring(0,p.length()-7):p;}
'''+listing+routes+r'''
int main(){
 setupServer();sdOK=false;server.get("/health");
 assert(server.status==200&&server.body=="PocketCamera OK\n"&&server.requests==1&&SD.files.empty());sdOK=true;
 for(auto dir:{"/DCIM","/Music","/Recordings","/Video"})SD.directory(dir);
 SD.add("/DCIM","/DCIM/one_ORIG.jpg");SD.add("/DCIM","/DCIM/one_FX.jpg");
 SD.add("/DCIM","/DCIM/two_ORIG.jpg");SD.add("/DCIM","/DCIM/two_FX.jpg.part");
 listFiles("/DCIM",".jpg");while(listDirectory)listStep();
 assert(files.size()==2&&files[0]=="/DCIM/one_FX.jpg"&&files[1]=="/DCIM/two_ORIG.jpg");
 assert(SD.exists("/DCIM/one_ORIG.jpg"));
 SD.files.clear();for(auto dir:{"/DCIM","/Music","/Recordings","/Video"})SD.directory(dir);
 SD.add("/DCIM","/DCIM/a&'b.jpg");SD.add("/DCIM","/DCIM/unfinished.jpg.part");SD.add("/DCIM","/DCIM/case.JPG");
 SD.add("/DCIM","/DCIM/folder.jpg",true);
 for(int i=0;i<250;++i)SD.add("/DCIM",String("/DCIM/photo-")+std::to_string(i)+".jpg");
 SD.add("/Music","/Music/test.wav");SD.add("/Recordings","/Recordings/test.wav");SD.add("/Video","/Video/test.avi");
 setupServer();
 assert(server.handlers.count("/view")==1);
 for(auto route:{"/","/download","/view"}){server.authorized=false;server.get(route,"/DCIM/a&'b.jpg");assert(!server.challenged&&server.status==200);}
 server.authorized=true;server.get("/");
 assert(server.status==200&&server.chunked&&server.finished&&server.contentCalls>200&&server.maxChunk<4096);
 assert(server.body.find("loading=\"lazy\"")!=String::npos);
 assert(server.body.find("a&amp;&#39;b.jpg")!=String::npos&&server.body.find("a%26%27b.jpg")!=String::npos);
 assert(server.body.find("unfinished")==String::npos&&server.body.find("folder.jpg")==String::npos);
 assert(server.body.find("photo-197.jpg")!=String::npos&&server.body.find("photo-198.jpg")==String::npos);
 assert(server.body.find("200")!=String::npos&&server.body.find("original JPEG")!=String::npos);
 std::ofstream(".cache/media-gallery-actual.html")<<server.body;
 for(auto path:{"/Music/test.wav","/Recordings/test.wav","/Video/test.avi"})assert(server.body.find(path)!=String::npos);
 server.get("/view","/DCIM/a&'b.jpg");assert(server.status==200&&server.type=="image/jpeg"&&server.disposition=="inline");
 server.get("/view","/DCIM/case.JPG");assert(server.status==200);
 server.get("/download","/DCIM/a&'b.jpg");assert(server.status==200&&server.disposition=="attachment; filename*=UTF-8''a%26%27b.jpg");
 SD.add("/Music","/Music/图 \"name\r\nx.wav");
 server.get("/download","/Music/图 \"name\r\nx.wav");
 assert(server.status==200&&server.disposition=="attachment; filename*=UTF-8''%E5%9B%BE%20%22name%0D%0Ax.wav");
 assert(server.disposition.find('\r')==String::npos&&server.disposition.find('\n')==String::npos);
 server.get("/download","/Music/test.wav");assert(server.status==200);
 for(auto path:{"/DCIM/../Music/test.wav","/DCIM/a\\b.jpg","/other/a.jpg","/DCIM/unfinished.jpg.part","/DCIM/unfinished.jpg.PART"}){
  server.get("/download",path);assert(server.status==403&&server.streamPath.empty());
  server.get("/view",path);assert(server.status==403&&server.streamPath.empty());
 }
 for(auto path:{"/Music/test.wav","/DCIM/test.json","/DCIM/sub/file.jpg"}){server.get("/view",path);assert(server.status==403);}
 server.get("/view","/DCIM/missing.jpg");assert(server.status==404);
 server.get("/view","/DCIM/folder.jpg");assert(server.status==404);
 server.connected=false;int opened=SD.opens;server.get("/");assert(SD.opens==opened);
 puts("PASS: actual gallery routes need no extra login, stream bounded lazy cards, cap directories, escape names, constrain paths and distinguish view/download");
}
'''
cache=root/'.cache';cpp=cache/'media_gallery_test.cpp';cpp.write_text(fixture,encoding='utf-8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host');exe=cache/'media_gallery_test.exe'
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17',str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True,cwd=root)
html=(cache/'media-gallery-actual.html').read_text(encoding='utf-8')
placeholder='data:image/svg+xml,%3Csvg xmlns=%22http://www.w3.org/2000/svg%22 width=%22400%22 height=%22300%22%3E%3Crect width=%22400%22 height=%22300%22 fill=%22%233c4840%22/%3E%3Ctext x=%22200%22 y=%22150%22 text-anchor=%22middle%22 fill=%22%23ece9da%22 font-family=%22sans-serif%22 font-size=%2220%22%3EPHOTO PLACEHOLDER%3C/text%3E%3C/svg%3E'
import re
html=re.sub(r'src="/view\?path=[^"]*"',lambda _: 'src="'+placeholder+'"',html)
html=html.replace('<header>','<header><p>HOST PREVIEW: placeholder images; device routes require the ADV file server.</p>',1)
(root/'docs/previews/media-gallery.html').write_text(html,encoding='utf-8')

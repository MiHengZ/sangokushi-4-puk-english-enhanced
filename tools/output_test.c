#include "../src/ddraw.c"  /* build in src: i686-w64-mingw32-gcc -O2 -msse2 -std=gnu99 -w -static -o output_test.exe ../tools/output_test.c -lgdi32 -luser32 -lwinmm -lole32 -lstrmiids -luuid -ldxguid -ladvapi32 -Wl,--image-base,0x10000000 */
static int step; 
static void pump(int ms){ DWORD t=GetTickCount(); MSG m; while(GetTickCount()-t<(DWORD)ms){ while(PeekMessageA(&m,0,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageA(&m);} Sleep(2);} }
static void shot(const char*n){ char b[64]; FILE*f; pump(700); sprintf(b,"%02d.ready",step); f=fopen(b,"w"); fclose(f); sprintf(b,"%02d.done",step); while(GetFileAttributesA(b)==INVALID_FILE_ATTRIBUTES) pump(20); printf("%d %s frames=%ld on=%d canvas=%dx%d\n",step,n,X.frames,X.on,X.w,X.h); fflush(stdout); step++; }
static void upd(int n){ int i,x,y; for(i=0;i<n;i++){ RECT r; int w=1+rand()%200,h=1+rand()%100,c=rand()&255; r.left=rand()%(640-w); r.top=rand()%(480-h); r.right=r.left+w; r.bottom=r.top+h; EnterCriticalSection(&g_cs); for(y=r.top;y<r.bottom;y++)for(x=r.left;x<r.right;x++) g_scr[y*g_spitch+x]=c^((x^y)&7); LeaveCriticalSection(&g_cs); mark(&r); pump(5);} }
int main(void){ int i,x,y; RECT c; WNDCLASSA k={0}; DWORD t; LONG f0; void *z=VirtualAlloc((void*)0x4d0000,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE); printf("fixed mem %p\n",z);
 GetModuleFileNameA(NULL,g_dir,MAX_PATH); *strrchr(g_dir,'\\')=0; InitializeCriticalSection(&g_cs); g_ev=CreateEventA(0,0,0,0); g_messages=1; g_autozoom=0; g_plain=0; g_laid_out=1; logmsg("harness"); steam_overlay();
 g_spitch=640; g_scr=malloc(640*480); for(y=0;y<480;y++)for(x=0;x<640;x++) g_scr[y*640+x]=(x/3+y/2)&255; for(i=0;i<256;i++) g_pal[i]=i*0x010203*5&0xffffff; 
 k.lpfnWndProc=DefWindowProcA; k.lpszClassName="hh"; k.hInstance=GetModuleHandleA(0); RegisterClassA(&k); g_wnd=CreateWindowA("hh","harness",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN|WS_VISIBLE,60,60,1000,700,0,0,k.hInstance,0); g_proc=(WNDPROC)SetWindowLongA(g_wnd,GWL_WNDPROC,(LONG)wndproc); srand(5);
 mark(NULL); CloseHandle(CreateThread(0,0,present_thread,0,0,0)); 
 shot("start"); upd(150); shot("partial"); SetWindowPos(g_wnd,0,40,40,1234,777,0); shot("resized"); upd(60); shot("partial2");
 for(i=0;i<40;i++){SetWindowPos(g_wnd,0,40,40,900+i*7,600+i*5,0);pump(10);} shot("live resize");
 set_full(1); shot("full"); upd(60); shot("full partial");
 g_film=malloc(640*480*4); g_fw=640; g_fh=480; for(i=0;i<60;i++){ EnterCriticalSection(&g_cs); for(x=0;x<640*480;x++) g_film[x]=(x/640*i)&255|((x%640)&255)<<8; g_film_on=g_film_got=1; LeaveCriticalSection(&g_cs); mark(NULL); pump(33);} shot("film");
 EnterCriticalSection(&g_cs); g_film_on=0; LeaveCriticalSection(&g_cs); mark(NULL); shot("film over");
 say("A small message"); pump(300); shot("label"); pump(2500); shot("label gone");
 EnterCriticalSection(&g_cs); g_sp.px=malloc(100*80); memset(g_sp.px,77,8000); g_sp.w=100; g_sp.h=g_sp.rows=80; g_sp.key=0x10; g_sp.x=300; g_sp.y=200; g_sp.on=1; LeaveCriticalSection(&g_cs); for(i=0;i<50;i++){ g_sp.x+=9; g_sp.y+=5; SetEvent(g_ev); pump(10);} shot("dragging"); drop(); shot("dropped");
 set_full(0); shot("window again"); ShowWindow(g_wnd,SW_MINIMIZE); pump(500); upd(5); ShowWindow(g_wnd,SW_RESTORE); shot("restored");
 f0=X.frames; t=GetTickCount(); pump(3000); printf("idle fps %.1f\n",(X.frames-f0)*1000./(GetTickCount()-t)); 
 t=GetTickCount(); DestroyWindow(g_wnd); printf("closed in %lu ms, stopped=%d\n",GetTickCount()-t,X.stopped); return 0; }

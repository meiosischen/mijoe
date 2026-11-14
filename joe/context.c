/* Literal selection actions and a shared, mouse/keyboard file picker.
 * Paths and selections are data, never shell or Ex command fragments. */
#include "types.h"
#include "vim.h"
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
#include <dirent.h>
#include <sys/wait.h>

enum { CTX_MENU=1, CTX_FILES, CTX_DIRTY, CTX_COLORS, CTX_BUFFERS };
static struct {
    BW *bw;
    int kind, x, y, width, height, selected, top, count, activate, dragging;
    char *selection, *directory, **files, *target;
    unsigned long *buffers;
    int actions[8], saved, pasting;
    char error[180];
} ctx;
static int suppress_release;
static const int highlight_colors[]={0xffff00,0xffa500,0xff0000,0xffc0cb,0xff00ff,0x800080,0x0000ff,0x00bfff,0x00ffff,0x008080,0x00ff00,0x008000,0x8b4513,0x808080,0xffffff,0x000000};
static const char *highlight_labels[]={"黄色 #FFFF00","橙色 #FFA500","红色 #FF0000","粉色 #FFC0CB","品红 #FF00FF","紫色 #800080","蓝色 #0000FF","天蓝 #00BFFF","青色 #00FFFF","蓝绿 #008080","亮绿 #00FF00","绿色 #008000","棕色 #8B4513","灰色 #808080","白色 #FFFFFF","黑色 #000000"};

int mj_context_active(void) { return ctx.kind!=0; }
int mj_context_kind(void) { return ctx.kind; }
int mj_context_count(void) { return ctx.count; }
int mj_context_selected(void) { return ctx.selected; }
int mj_context_top(void) { return ctx.top; }

static void context_close(void)
{
    int i;
    for(i=0;ctx.files && i<ctx.count;++i) joe_free(ctx.files[i]);
    if(ctx.files)joe_free(ctx.files);
    if(ctx.buffers)joe_free(ctx.buffers);
    if(ctx.selection)joe_free(ctx.selection);
    if(ctx.directory)joe_free(ctx.directory);
    if(ctx.target)joe_free(ctx.target);
    memset(&ctx,0,sizeof(ctx));
    ttputs("\033[?25h");updall();staupd=dostaupd=1;
}
static char *context_directory(BW *bw, int *saved)
{
    char cwd[4096], *path=tw_full_path(bw->b), *slash;
    struct stat status;
    *saved=*path && !stat(path,&status) && S_ISREG(status.st_mode);
    if(*path) {
        slash=strrchr(path,'/');
        if(slash) { if(slash==path)slash[1]=0;else *slash=0;return path; }
    }
    joe_free(path);
    return zdup(getcwd(cwd,sizeof(cwd)) ? cwd : ".");
}
static void layout(Screen *screen)
{
    int visible;
    if(ctx.kind==CTX_FILES || ctx.kind==CTX_BUFFERS) {
        ctx.width=(int)screen->w*4/5;ctx.height=(int)screen->h*3/4;
        if(ctx.width<24)ctx.width=screen->w;
        if(ctx.height<6)ctx.height=screen->h;
        ctx.x=(screen->w-ctx.width)/2;ctx.y=(screen->h-ctx.height)/2;
    } else {
        ctx.width=ctx.kind==CTX_DIRTY ? 64 : 44;
        if(ctx.width>screen->w)ctx.width=screen->w;
        ctx.height=ctx.count+3;if(ctx.height>screen->h)ctx.height=screen->h;
        if(ctx.x+ctx.width>screen->w)ctx.x=screen->w-ctx.width;
        if(ctx.y+ctx.height>screen->h)ctx.y=screen->h-ctx.height;
        if(ctx.x<0)ctx.x=0;if(ctx.y<0)ctx.y=0;
    }
    visible=ctx.height-3;if(visible<1)visible=1;
    if(ctx.selected<ctx.top)ctx.top=ctx.selected;
    if(ctx.selected>=ctx.top+visible)ctx.top=ctx.selected-visible+1;
    if(ctx.top>ctx.count-visible)ctx.top=ctx.count-visible;
    if(ctx.top<0)ctx.top=0;
}
int mj_context_open(int x,int y)
{
    W *w=maint->curwin;
    if(!(w->watom->what&TYPETW) || mj_recent_active() || vim_grep_active() || vim_substitute_active() || vim_command_active())return 0;
    if(mj_context_active())context_close();
    ctx.bw=(BW *)w->object;
    if(ctx.bw->b->pid || lf_pending(ctx.bw->b)){memset(&ctx,0,sizeof(ctx));return 0;}
    ctx.kind=CTX_MENU;ctx.x=x;ctx.y=y;
    ctx.directory=context_directory(ctx.bw,&ctx.saved);
    ctx.selection=vim_context_selection(ctx.bw);
    if(ctx.selection) {ctx.actions[ctx.count++]=1;ctx.actions[ctx.count++]=2;ctx.actions[ctx.count++]=3;}
    if(vim_temp_count(ctx.bw->b)){if(ctx.selection)ctx.actions[ctx.count++]=7;ctx.actions[ctx.count++]=6;}
    ctx.actions[ctx.count++]=4;ctx.actions[ctx.count++]=5;ctx.actions[ctx.count++]=8;
    layout(maint);ttputs("\033[?25l");staupd=dostaupd=1;return 1;
}
static int compare_names(const void *a,const void *b) { return strcmp(*(char *const *)a,*(char *const *)b); }
static void open_picker(void)
{
    DIR *dir=opendir(ctx.directory);
    struct dirent *entry;
    if(!dir){strcpy(ctx.error,"Cannot read directory (permissions or missing path).");return;}
    ctx.kind=CTX_FILES;ctx.count=ctx.selected=ctx.top=0;
    while((entry=readdir(dir))) {
        char *path;
        struct stat status;
        if(!strcmp(entry->d_name,".") || !strcmp(entry->d_name,".."))continue;
        path=vsfmt(NULL,0,"%s/%s",ctx.directory,entry->d_name);
        if(!stat(path,&status) && S_ISREG(status.st_mode)) {
            if(!(ctx.count%128))ctx.files=(char **)joe_realloc(ctx.files,(ctx.count+128)*sizeof(char *));
            ctx.files[ctx.count++]=zdup(entry->d_name);
        }
        obj_free(path);
    }
    closedir(dir);
    if(ctx.count)qsort(ctx.files,ctx.count,sizeof(char *),compare_names);
    ctx.error[0]=0;layout(maint);updall();
}
int mj_context_directory(BW *bw,const char *path)
{
    DIR *probe=opendir(path);
    if(!probe){msgnw(bw->parent,"Cannot read directory (permissions or missing path).");return -1;}
    closedir(probe);
    context_close();ctx.bw=bw;ctx.directory=zdup(path);ctx.kind=CTX_MENU;
    open_picker();ttputs("\033[?25l");staupd=dostaupd=1;return 0;
}
static void switch_file(int save)
{
    BW *bw=ctx.bw;
    char *path=zdup(ctx.target);
    context_close();
    /* Keep the old dirty buffer when not saving, just like :e. Never discard
     * it implicitly. Both named and unnamed saves use the normal file engine. */
    if(save && usavenow(bw->parent,0)) {joe_free(path);return;}
    if(save && bw->b->changed) {joe_free(path);return;}
    vim_context_open_file(bw,path);joe_free(path);
}
static void activate(void)
{
    if(ctx.kind==CTX_MENU) {
        int action=ctx.actions[ctx.selected];
        if(action==8){
            int i,n=vim_buffer_count();if(n<2)return;
            ctx.kind=CTX_BUFFERS;ctx.count=n;ctx.top=0;ctx.selected=vim_buffer_rank(ctx.bw->b)-1;
            ctx.files=joe_malloc(n*sizeof(char *));ctx.buffers=joe_malloc(n*sizeof(unsigned long));
            for(i=0;i<n;++i){B *b=vim_buffer_at(i+1);char *label;
                ctx.buffers[i]=vim_buffer_number(b);
                label=vsfmt(NULL,0,"%d  :b %lu  %s%s%s",i+1,ctx.buffers[i],b==ctx.bw->b ? "* " : "",b->changed ? "+ " : "",b->name ? b->name : "[No Name]");
                ctx.files[i]=zdup(label);obj_free(label);
            }
            layout(maint);updall();return;
        }
        if(action==3){ctx.kind=CTX_COLORS;ctx.count=16;ctx.selected=ctx.top=0;layout(maint);updall();return;}
        if(action==6){BW *bw=ctx.bw;context_close();vim_temp_clear(bw->b);updall();staupd=dostaupd=1;return;}
        if(action==4){open_picker();return;}
        if(action==5) {
            pid_t child;int status;
            char *path;
            if(!ctx.saved){strcpy(ctx.error,"Save the file before opening its directory.");return;}
            path=zdup(ctx.directory);context_close();
            child=fork();
            if(!child){execl("/usr/bin/open","open","--",path,(char *)NULL);_exit(127);}
            if(child>0){while(waitpid(child,&status,0)<0 && errno==EINTR);}
            joe_free(path);return;
        } else {
            BW *bw=ctx.bw;char *text=zdup(ctx.selection);
            context_close();vim_context_action(bw,action,text);joe_free(text);return;
        }
    } else if(ctx.kind==CTX_BUFFERS) {
        BW *bw=ctx.bw;unsigned long number=ctx.buffers[ctx.selected];context_close();vim_buffer_activate(bw,number);return;
    } else if(ctx.kind==CTX_COLORS) {
        BW *bw=ctx.bw;char *text=zdup(ctx.selection);int color=highlight_colors[ctx.selected];
        context_close();vim_context_action(bw,100+color,text);joe_free(text);return;
    } else if(ctx.kind==CTX_FILES) {
        if(!ctx.count)return;
        ctx.target=joe_malloc(strlen(ctx.directory)+strlen(ctx.files[ctx.selected])+2);
        sprintf(ctx.target,"%s/%s",ctx.directory,ctx.files[ctx.selected]);
        if(ctx.bw->b->changed) {
            int i;
            for(i=0;i<ctx.count;++i)joe_free(ctx.files[i]);joe_free(ctx.files);ctx.files=NULL;
            ctx.kind=CTX_DIRTY;ctx.count=3;ctx.selected=2;ctx.top=0;layout(maint);updall();
        } else switch_file(0);
    } else {
        if(ctx.selected==2){context_close();return;}
        switch_file(ctx.selected==0);
    }
}
int mj_context_key(int key)
{
    int next=ctx.selected,visible;
    if(!ctx.kind)return 0;
    layout(maint);visible=ctx.height-3;if(visible<1)visible=1;
    if(key==VIM_PASTE){ctx.pasting=1;return 1;}
    if(ctx.pasting){if(key==VIM_PASTE_END)ctx.pasting=0;return 1;}
    if(ctx.activate){ctx.activate=0;activate();return 1;}
    if(key==27 || key==3 || key=='q'){context_close();return 1;}
    if(key==13 || key==10){activate();return 1;}
    if(key==VIM_DOWN || key==14 || key=='j' || key==KEY_MWDOWN)++next;
    if(key==VIM_UP || key==16 || key=='k' || key==KEY_MWUP)--next;
    if(key==VIM_PGDN)next+=visible;
    if(key==VIM_PGUP)next-=visible;
    if(key==VIM_HOME || key=='g')next=0;
    if(key==VIM_END || key=='G')next=ctx.count-1;
    if(next<0)next=0;if(next>=ctx.count)next=ctx.count ? ctx.count-1 : 0;
    ctx.selected=next;layout(maint);staupd=dostaupd=1;return 1;
}
int mj_context_input(va_list args) {return mj_context_key(va_arg(args,int));}
int mj_context_mouse(int event,int x,int y)
{
    int row,visible;
    if(event==3 && suppress_release){suppress_release=0;return 1;}
    if(!ctx.kind)return 0;
    layout(maint);visible=ctx.height-3;
    if(event==3){ctx.dragging=0;return 1;}
    if((event==1 || event==2) && ctx.kind==CTX_FILES && ctx.count>visible && x==ctx.x+ctx.width-1 && y>ctx.y && y<ctx.y+ctx.height-2) {
        row=(y-ctx.y-1)*(ctx.count-1)/(visible>1 ? visible-1 : 1);
        ctx.selected=row;ctx.dragging=1;layout(maint);return 1;
    }
    if(event==1 || event==4) {
        if(x<=ctx.x || x>=ctx.x+ctx.width-1 || y<=ctx.y || y>=ctx.y+ctx.height-2){context_close();suppress_release=1;return 1;}
        row=ctx.top+y-ctx.y-1;
        if(row<ctx.count){ctx.selected=row;ctx.activate=1;suppress_release=1;}
    }
    return 1;
}
/* Escape display-only controls; keep the original name/path bytes intact. */
static char *display_text(const char *text,struct charmap *map)
{
    char *utf8=my_iconv(NULL,utf8_map,text,map),*safe=vsdupz("");
    const unsigned char *p=(const unsigned char *)utf8;
    char escape[8];
    while(*p){if(*p<32 || *p==127){sprintf(escape,"\\x%02x",*p);safe=vsncpy(sv(safe),sz(escape));}else safe=vsadd(safe,*p);++p;}
    return safe;
}
int mj_context_render(Screen *screen)
{
    static const char *labels[]={"", "复制到剪贴板", "grep 选中文本", "set-hl 高亮全部选中文本", "切换文件…", "打开当前文件所在目录", "取消高亮背景（当前文件全部）", "取消选中文本高亮背景", "切换当前窗口…"};
    static const char *dirty[]={"保存并切换", "不保存并切换（修改保留在缓冲区）", "取消"};
    int y,visible,thumb,start;
    SCRN *t=screen->t;
    if(!ctx.kind)return 0;
    layout(screen);if(ctx.width<4 || ctx.height<4)return 1;
    ttputs("\033[?25l");visible=ctx.height-3;
    thumb=ctx.count>visible ? visible*visible/ctx.count : visible;if(thumb<1)thumb=1;
    start=ctx.count>visible ? ctx.top*(visible-thumb)/(ctx.count-visible) : 0;
    for(y=0;y<ctx.height;++y) {
        int at=(ctx.y+y)*screen->w+ctx.x,index=ctx.top+y-1,attr=bg_menu;
        char title[100],*text=NULL,*converted;
        const char *label="";
        if(!y) {
            if(ctx.kind==CTX_BUFFERS){label="切换窗口（按打开时间）";}
            else if(ctx.kind==CTX_FILES){sprintf(title,"切换文件 %d/%d",ctx.count ? ctx.selected+1 : 0,ctx.count);label=title;}
            else label=ctx.kind==CTX_COLORS ? "选择高亮背景颜色" : ctx.kind==CTX_DIRTY ? "当前文件有未保存的修改" : "右键菜单";
            attr=(bg_menu&~FG_MASK)|FG_BCYAN|BOLD;
        } else if(y==ctx.height-1)label="↑↓ / PgUp PgDn / Enter / Esc";
        else if(y==ctx.height-2) {
            if(ctx.error[0])label=ctx.error;
            else if(ctx.kind==CTX_FILES)text=display_text(ctx.directory,locale_map);
        } else if(index<ctx.count) {
            if(ctx.kind==CTX_FILES || ctx.kind==CTX_BUFFERS)text=display_text(ctx.files[index],locale_map);
            else label=ctx.kind==CTX_COLORS ? highlight_labels[index] : ctx.kind==CTX_DIRTY ? dirty[index] : labels[ctx.actions[index]];
            if(ctx.kind==CTX_COLORS){attr=vim_temp_color(highlight_colors[index]);if(index==ctx.selected){sprintf(title,"> %s",label);label=title;}}
            else if(index==ctx.selected)attr=selectatr;
            if(ctx.kind==CTX_MENU && ctx.actions[index]==8 && vim_buffer_count()<2)attr=FG_NOT_DEFAULT|(8<<FG_SHIFT)|(bg_menu&BG_MASK);
            if(ctx.kind==CTX_MENU && ctx.actions[index]==5 && !ctx.saved){label="打开当前文件所在目录（未保存）";attr=bg_menu;}
        } else if(ctx.kind==CTX_FILES && !ctx.count && y==1)label="当前目录没有文件";
        if(text)label=text;
        converted=my_iconv(NULL,locale_map,label,utf8_map);
        genfield(t,t->scrn+at+1,t->attr+at+1,ctx.x+1,ctx.y+y,0,converted,zlen(converted),attr,ctx.width-2,0,NULL);
        obj_free(converted);
        outatr(locale_map,t,t->scrn+at,t->attr+at,ctx.x,ctx.y+y,!y || y==ctx.height-1 ? '+' : '|',bg_menu);
        outatr(locale_map,t,t->scrn+at+ctx.width-1,t->attr+at+ctx.width-1,ctx.x+ctx.width-1,ctx.y+y,!y || y==ctx.height-1 ? '+' : ctx.kind==CTX_FILES && ctx.count>visible && y<=visible ? (y-1>=start && y-1<start+thumb ? '#' : ':') : '|',bg_menu);
    }
    return 1;
}
#endif

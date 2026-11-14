/*
 *	Editor startup and main edit loop
 *	Copyright
 *		(C) 1992 Joseph H. Allen
 *
 * 	This file is part of JOE (Joe's Own Editor)
 */
#include "types.h"
#include "vim.h"

#ifdef MOUSE_GPM
#include <gpm.h>
#endif

char *exmsg = NULL;		/* Message to display when exiting the editor */
char *xmsg;			/* Message to display when starting the editor */
int usexmouse=0;
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
int xmouse=1; /* Context menus need terminal mouse reports; --mouse opts out. */
#else
int xmouse=0;
#endif
int nonotice;
int noexmsg = 0;
int pastehack;
int helpon;

Screen *maint;			/* Main edit screen */

/* Make windows follow cursor */

void dofollows(void)
{
	W *w = maint->curwin;

	do {
		if (w->y != -1 && w->h && w->watom->follow && w->object)
			w->watom->follow(w);
		w = (W *)(w->link.next);
	} while (w != maint->curwin);
}

/* Update screen */

volatile int dostaupd = 1;

void edupd(int flg)
{
	W *w;
	ptrdiff_t wid, hei;
	char *gc = vsmk(1);

	/* dostaupd is set once a second to force status line update */
	if (dostaupd) {
		staupd = 1; /* Flag for status update in disptw */
		dostaupd = 0;
	}
	/* Resize screen if necessary */
	ttgtsz(&wid, &hei);
	if (nresize(maint->t, wid, hei)) {
		sresize(maint);
#ifdef MOUSE_GPM
		gpm_mx = wid;
		gpm_my = hei;
#endif
	}
	/* Move windows so that cursors stays on screen */
	dofollows();
	ttflsh();
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
    mijoe_macos_gui_frame(1);
#endif
	/* Send scrolling commands to terminal */
	nscroll(maint->t, BG_COLOR(bg_text));
	/* Display help */
	help_display(maint);
	/* Update all windows */
	w = maint->curwin;
	do {
		if (w->y != -1) {
			if (w->object && w->watom->disp)
				w->watom->disp(w, flg);
			msgout(w);
		}
		w = (W *) (w->link.next);
	} while (w != maint->curwin);
	/* Set cursor position */
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
    if (!mj_context_render(maint))
#endif
	if (!mj_recent_render(maint) && !vim_grep_render(maint)) cpos(maint->t, maint->curwin->x + maint->curwin->curx, maint->curwin->y + maint->curwin->cury);
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
    mijoe_macos_gui_frame(0);
#endif
	staupd = 0;
	obj_free(gc);
}

static int ahead = 0;	/* Set when typeahead from before editor started is exhausted */
static int ungot = 0;
static int ungotc = 0;

void nungetc(int c)
{
	if (c != 'C' - '@' && c != 'M' - '@' && c != -1) {
		chmac();
		ungot = 1;
		ungotc = c;
	}
}

MACRO *type_backtick;

/* Execute a macro every nn seconds */

time_t last_timer_time = 0;
time_t cur_time;
time_t timer_macro_delay;
MACRO *timer_macro;

MACRO *timer_play()
{
	cur_time = time(NULL);
	if (timer_macro && timer_macro_delay && cur_time >= last_timer_time + timer_macro_delay) {
		last_timer_time = cur_time;
		return timer_macro;
	}
	return 0;
}

/* Main loop */

KBD *shell_kbd;

int edloop()
{
	int ret = 0;

	/* Here is the loop.  Loop while we're not exiting the editor (or query is not done)... */
	while (!leave) {
		W *w;
		MACRO *m;
		BW *bw;
		int c, macro_decoded=0, macro_event=0;
		int auto_off = 0;
		int word_off = 0;
		int spaces_off = 0;

		/* Free exit message if we're not leaving */
		if (exmsg) {
			obj_free(exmsg);
			exmsg = NULL;
		}
        /* Native paste arrives as one bracketed input burst.  Keep applying
         * its bytes in order, but do not repaint the complete editor between
         * characters while another byte is already waiting.  The closing
         * bracket leaves paste mode and the next loop publishes one complete
         * frame, so cursor, status and damage remain atomic. */
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
        if (!(vim_gui_pasting() && ttcheck())) {
#endif
            /* Update the screen */
            vim_substitute_prompt();
		    edupd(1);
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
		    mijoe_macos_gui_update();
        }
#endif
		/* Set ahead when typeahead from before editor startup is done */
		if (!ahead && !have)
			ahead = 1;
		/* Get next character (including nungetc() one) */
		if ((macro_event=vim_macro_next(&c,&macro_decoded))) { /* replay through the original dispatch path */ }
        else if (ungot) {
			c = ungotc;
			ungot = 0;
		} else {
            mj_external_waiting=1;
			c = vim_enabled ? vim_getch() : ttgetch();
            mj_external_waiting=0;
        }

		/* Clear temporary messages */
		w = maint->curwin;
		do {
			if (w->y != -1) {
				msgclr(w);
			}
			w = (W *) (w->link.next);
		} while (w != maint->curwin);

		/* Deal with typeahead from before editor starting: tty was in
		   cooked mode so it converted carriage returns to line
		   feeds.  Convert them back here. */
	
		if (!ahead && c == 10)
			c = 13;
		
		more_no_auto:
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
		if (c == MIJOE_GUI_KEY && !vim_gui_pasting() && mijoe_macos_gui_pending()) {
			co_call(mijoe_macos_gui_action);
			continue;
		}
#endif
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
        if (mj_context_active() && (maint->curwin->watom->what & TYPETW)) { c=macro_decoded ? c : vim_readkey(c); co_call(mj_context_input,c); continue; }
#endif
        if (mj_recent_active()) { c=macro_decoded ? c : vim_readkey(c); co_call(mj_recent_input,c); continue; }
        if (vim_grep_active() || vim_substitute_active()) { c=macro_decoded ? c : vim_readkey(c); vim_macro_capture(c,1); co_call(vim_input,c); vim_macro_applied(); continue; }
        if ((maint->curwin->watom->what & TYPETW) && lf_pending(((BW *)maint->curwin->object)->b)) {
            vim_macro_capture(c,0); lf_prompt_key((BW *)maint->curwin->object,c); vim_macro_applied(); continue;
        }
		/* Vim consumes only ordinary text windows. Prompts, menus and shells
		 * retain their own keyboard maps and coroutine lifecycle. */
		if ((!macro_event || macro_decoded) && (vim_enabled || ((maint->curwin->watom->what & TYPETW) && lf_active(((BW *)maint->curwin->object)->b))) && (maint->curwin->watom->what & TYPETW) &&
		    !((BW *)maint->curwin->object)->b->pid &&
            (!((BW *)maint->curwin->object)->o.hex || lf_active(((BW *)maint->curwin->object)->b) || c==':' || vim_command_active()) &&
		    (c < KEY_MDOWN || c > KEY_MRDRAG) && !vim_native_key(c)) {
			c=macro_decoded ? c : vim_readkey(c);
            vim_macro_capture(c,1); co_call(vim_input,c); vim_macro_applied();
			continue;
		}

		vim_macro_capture(c,0);
		/* Give key to current keyboard handler: it returns a macro to execute when
		   a full sequence is decoded. Use special kbd if we're handing data to a shell window */
		bw = (BW *)maint->curwin->object;
		if (shell_kbd && (maint->curwin->watom->what & TYPETW) && bw->b->pid && !bw->b->vt && piseof(bw->cursor))
			m = dokey(shell_kbd, c);
		else if ((maint->curwin->watom->what & TYPETW) && bw->b->pid && bw->b->vt && bw->cursor->byte == bw->b->vt->vtcur->byte)
			m = dokey(bw->b->vt->kbd, c);
		else
			m = dokey(maint->curwin->kbd, c);

		/* leading part of backtick hack... */
		/* should only do this if backtick is uquote, but you're not likely to get quick typeahead with ESC ' as uquote */
		if (pastehack && m && m->cmd && m->cmd->func == uquote && ttcheck()) {
			m = type_backtick;
		}

		/* disable autoindent if it looks like a mouse paste... */
		if (pastehack && m && m->cmd && (m->cmd->func == utype || m->cmd->func == urtn) && (maint->curwin->watom->what & TYPETW) &&
		    (bw->o.autoindent || bw->o.wordwrap || bw->o.spaces) && ttcheck()) {
			auto_off = bw->o.autoindent;
			bw->o.autoindent = 0;
			word_off = bw->o.wordwrap;
			bw->o.wordwrap = 0;
			spaces_off = bw->o.spaces;
			bw->o.spaces = 0;
		}

		if (maint->curwin->main && maint->curwin->main != maint->curwin) {
			ptrdiff_t x = maint->curwin->kbd->x;

			maint->curwin->main->kbd->x = x;
			if (x)
				maint->curwin->main->kbd->seq[x - 1] = maint->curwin->kbd->seq[x - 1];
		}
		if (!m) {
			m = timer_play();
			c = NO_MORE_DATA;
		}
		/* Execute macro */
		if (m) {
			ret = co_call(exemac, m, c);
            vim_macro_result(ret);
			/* ret = exemac(m, c); */
		}

		/* trailing part of backtick hack... */
		/* for case where ` is very last character of pasted block */
		while (pastehack && !leave && m && (m == type_backtick || (m->cmd && (m->cmd->func == utype || m->cmd->func == urtn))) && ttcheck() && havec == '`') {
			ttgetch();
			ret = co_call(exemac, type_backtick, NO_MORE_DATA);
		}

		/* trailing part of disabled autoindent */
		if (pastehack && !leave && m && (m == type_backtick || (m->cmd && (m->cmd->func == utype || m->cmd->func == urtn))) && ttcheck()) {
			if (ungot) {
				c = ungotc;
				ungot = 0;
			} else
				c = ttgetch();
			goto more_no_auto;
		}

		/* Restore modes */
		if (!leave && maint->curwin->watom->what & TYPETW) {
			bw = (BW *)maint->curwin->object;

			if (auto_off) {
				auto_off = 0;
				bw->o.autoindent = 1;
			}

			if (word_off) {
				word_off = 0;
				bw->o.wordwrap = 1;
			}
			if (spaces_off) {
				spaces_off = 0;
				bw->o.spaces = 1;
			}
		}

        vim_macro_applied();
	}

	/* prompt can force return of error, which aborts macro */
	return ret;
}

#ifdef __MSDOS__
extern void setbreak();
extern int breakflg;
#endif

const char * const *mainenv;

B *startup_log = NULL;
static int logerrors = 0;

char i_msg[128];

void internal_msg(char *s)
{
	P *t = pdup(startup_log->eof, "internal_msg");
	binss(t, s);
	prm(t);
#if defined(JOEWIN) && defined(DEBUG)
	OutputDebugStringA((LPSTR)s);
#endif
}

void setlogerrs(void)
{
	logerrors = 1;
}

/* Opens new bw with startup log */
int ushowlog(W *w, int k)
{
	if (startup_log) {
		B *copied;
		BW *newbw;
		void *object;
		
		if (uduptw(w, k)) {
			return -1;
		}
		
		copied = bcpy(startup_log->bof, startup_log->eof);
		copied->name = zdup("* Startup Log *");
		copied->internal = 1;
		
		newbw = (BW *) maint->curwin->object;
		object = newbw->object;
		w = newbw->parent;
		bwrm(newbw);
		w->object = (void *) (newbw = bwmk(w, copied, 0, NULL));
		wredraw(newbw->parent);
		newbw->object = object;
		
#ifdef JOEWIN
		notify_new_buffer(copied);
#endif

		return 0;
	}
	
	return 1;
}

/* Process the default JOE configuration, regardless of the executable name. */

CAP *cap;
char **argv;

int joerc()
{
	struct stat sbuf;
	int c;
	char *s;
	char *t;
	time_t time_rc;
#ifdef __MSDOS__
	char *rundir;
#endif
	
#if defined(__MSDOS__) || defined(JOEWIN)
	_fmode = O_BINARY;
#endif

#ifdef __MSDOS__

	s = vscpyz(NULL, "joerc");
	c = procrc(cap, s);
	if (c == 0)
		goto donerc;
	if (c == 1) {
		logerror_1(joe_gettext(_("There were errors in '%s'.  Falling back on default.\n")), s);
	}

	rundir = dirprt(argv[0]);
	s = vsncpy(NULL, 0, sv(rundir));
	s = vsncpy(sv(s), sc("joerc"));
	c = procrc(cap, s);
	if (c == 0)
		goto donerc;
	if (c == 1) {
		logerror_1(joe_gettext(_("There were errors in '%s'.  Falling back on default.\n")), s);
	}
#else

	/* Use the single default key layout; message translations are separate. */
#if defined(JOEWIN) || (defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS))
	/* Packaged ports compute the configuration directory at runtime. */
	t = vsncpy(NULL, 0, sz(JOERC));
#else
	t = vsncpy(NULL, 0, sc(JOERC));
#endif
	t = vsncpy(sv(t), sc("joerc"));
	if (!stat(t,&sbuf))
		time_rc = sbuf.st_mtime;
	else
		time_rc = 0;

	/* Personal settings are rooted at ~/.mj; keep legacy files as backups. */
    mj_profile_migrate();
    mj_recent_initialize();
    s=mj_profile_path("joerc",0);
    if (s) {
        c=procrc(cap,s);
        if (!c) goto donerc;
        if (c==1) logerror_1("Errors in personal joerc: %s",s);
    }

	s = t;
	c = procrc(cap, s);
	if (c == 0)
		goto donerc;
	if (c == 1) {
		logerror_1(joe_gettext(_("There were errors in '%s'.  Falling back on default.\n")), s);
	}

	/* Try built-in joerc */
	s = vscpyz(NULL, "*joerc");
	c = procrc(cap, s);
	if (c == 0)
		goto donerc;
	if (c == 1) {
		logerror_1(joe_gettext(_("There were errors in '%s'.  Falling back on default.\n")), s);
	}
#endif

	logerror_1(joe_gettext(_("Couldn't open '%s'\n")), s);
	return 1;

	donerc:

    mj_profile_configure();
	if (validate_rc()) {
		logerror_0(joe_gettext(_("rc file has no :main key binding section or no bindings.  Bye.\n")));
		return 1;
	}

	return 0;
}

/* Copy environment variables to global variables */

void process_env()
{
	char *s;

	if ((s = getenv("LINES")) != NULL)
		sscanf(s, "%d", &env_lines);

	if ((s = getenv("COLUMNS")) != NULL)
		sscanf(s, "%d", &env_columns);

	if ((s = getenv("BAUD")) != NULL)
		sscanf(s, "%u", (unsigned *)&Baud);

	if (getenv("DOPADDING"))
		dopadding = 1;

	if (getenv("NOXON"))
		noxon = 1;

	if ((s = getenv("JOETERM")) != NULL)
		joeterm = s;

}

void setup_mouse()
{
#ifndef JOEWIN
	char *s;

	/* initialize mouse support */
	if (xmouse && (s=(char *)getenv("TERM")) && (strstr(s,"xterm")
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
        || strstr(s,"screen") || strstr(s,"tmux")
#endif
        ))
		usexmouse=1;
#else
	usexmouse = xmouse;
#endif
}

int process_global_options()
{
	int c;
	/* Process global options */
	for (c = 1; argv[c]; ++c) {
		if (!strcmp(argv[c], "-help") || !strcmp(argv[c], "--help")) {
			printf("Joe's Own Editor v%s\n\n", VERSION);
			printf("Usage: %s [global-options] [ [local-options] filename ]...\n\n", argv[0]);
			printf("Global options:\n");
			cmd_help(0);
			printf("\nLocal options:\n");
			printf("    %-23s Start cursor on specified line\n", "+nnn");
			cmd_help(1);
			return 1;
		} else if (argv[c][0] == '-') {
			if (argv[c][1] == '-' && !argv[c][2])
				break;
			if (argv[c][1])
				switch (glopt(argv[c] + 1, argv[c + 1], NULL, 1)) {
				case 0:
					logerror_1(joe_gettext(_("Unknown option '%s'\n")), argv[c]);
					break;
				case 1:
					break;
				case 2:
					++c;
					break;
			} else
				idleout = 0;
		}
	}
	
	return 0;
}

#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
static char *startup_directory;
#endif

void process_args()
{
	int c;
	int backopt;
	int omid;
	int opened = 0;
	int filesonly;

	/* The business with backopt is to load the file first, then apply file
	 * local options afterwords */

	/* orphan is not compatible with exemac()- macros need a window to exist */
	for (c = 1, backopt = 0, filesonly = 0; argv[c]; ++c)
		if (!filesonly && argv[c][0] == '+' && argv[c][1]>='0' && argv[c][1]<='9') {
			if (!backopt)
				backopt = c;
		} else if (!filesonly && argv[c][0] == '-' && argv[c][1]) {
			if (argv[c][1] == '-' && !argv[c][2])
				filesonly = 1;
			else {
				if (!backopt)
					backopt = c;
				if (glopt(argv[c] + 1, argv[c + 1], NULL, 0) == 2)
					++c;
			}
		} else {
			B *b;
            BW *bw = NULL;
            int er;
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
            struct stat directory_status;
            if(!stat(argv[c],&directory_status) && S_ISDIR(directory_status.st_mode)) {
                if(!startup_directory)startup_directory=zdup(argv[c]);
                backopt=0;continue;
            }
#endif
            b = bfind(argv[c]);
            er = berror;

			/* This is too annoying */
			/* set_current_dir(argv[c],1); */

			setup_history(&filehist);
			append_history(filehist,sz(argv[c]));

			/* wmktw inserts the window before maint->curwin */
			if (!orphan || !opened) {
				bw = wmktw(maint, b);
				if (er)
					msgnwt(bw->parent, joe_gettext(msgs[-er]));
			} else {
				off_t line;
				b->orphan = 1;
				b->oldcur = pdup(b->bof, "main");
				pline(b->oldcur, get_file_pos(b->name));
				p_goto_bol(b->oldcur);
				line = b->oldcur->line - (maint->h - 1) / 2;
				if (line < 0)
					line = 0;
				b->oldtop = pdup(b->oldcur, "main");
				pline(b->oldtop, line);
				p_goto_bol(b->oldtop);
			}
			if (bw) {
				off_t lnum = 0;

				bw->o.readonly = bw->b->rdonly;
				if (backopt) {
					while (backopt != c) {
						if (argv[backopt][0] == '+') {
							lnum = ztoo(argv[backopt] + 1);
							++backopt;
						} else {
							lf_startup_option(bw->b,argv[backopt]+1);
							if (glopt(argv[backopt] + 1, argv[backopt + 1], &bw->o, 0) == 2)
								backopt += 2;
							else
								backopt += 1;
						}
					}
				}
				/* bw->b->o = bw->o; */
				lazy_opts(bw->b, &bw->o);
				bw->o = bw->b->o;
				bw->b->rdonly = bw->o.readonly;
                if (!er) mj_recent_record(bw,1);
				/* Put cursor in window, so macros work properly */
				maint->curwin = bw->parent;
				/* Hmm... window might not exist any more... depends on what macro does... */
				if (lnum > 0)
					pline(bw->cursor, lnum - 1);
				else
					pline(bw->cursor, get_file_pos(bw->b->name));
				p_goto_bol(bw->cursor);
				/* Execute macro */
				if (er == -1 && bw->o.mnew)
					exmacro(bw->o.mnew, 1, NO_MORE_DATA);
				if (er == 0 && bw->o.mold)
					exmacro(bw->o.mold, 1, NO_MORE_DATA);
				/* Go back to first window so windows are in same order as command line  */
				if (opened)
					wnext(maint);
				
			}
			opened = 1;
			backopt = 0;
		}
	if (opened) {
		/* Show all files on the screen */
		wshowall(maint);
		/* Temporarily set 'mid' option so that cursor is centered
		   in each window */
		omid = opt_mid;
		opt_mid = 1;
		dofollows();
		opt_mid = omid;
	} else {
		/* Create empty window */
		BW *bw = wmktw(maint, bfind(""));

		if (bw->o.mnew)
			exmacro(bw->o.mnew, 1, NO_MORE_DATA);
	}
	/* Set window with cursor to first window on screen */
	maint->curwin = maint->topwin;
#ifdef JOEWIN
	notify_selection();
#endif
}

/* Show startup log if there were any messages */

void show_startup_log()
{
	if (logerrors) {
		B *copied = bcpy(startup_log->bof, startup_log->eof);
		BW *bw = wmktw(maint, copied);
		copied->name = zdup(startup_log->name);
		copied->internal = 1;
		maint->curwin = bw->parent;
#ifdef JOEWIN
		notify_selection();
#endif
		wshowall(maint);
	}
}

/* Set up piping into JOE */

void setup_pipein()
{
	if (!idleout && modify_logic((BW *)maint->curwin->object, ((BW *)maint->curwin->object)->b)) {
		/* Start shell going in first window */
		/* This is silly- mpx should be able to just read from stdin */

		char **a = vamk(3);
		a = vaadd(a, vsncpy(NULL, 0, sc("/bin/sh")));
		a = vaadd(a, vsncpy(NULL, 0, sc("-c")));
		a = vaadd(a, vsncpy(NULL, 0, sc("/bin/cat")));

		cstart((BW *)maint->curwin->object, "/bin/sh", a, NULL, 0, 1, NULL, 0);
	}
}
/* Scheduler wants us to get some work */

SCRN *main_scrn;

char *startup_gc;

#ifdef JOEWIN
int joe_main(int argc, char **real_argv, const char * const *envv)
#else
int main(int argc, char **real_argv, const char * const *envv)
#endif
{
	/* Save arguments */
	argv = real_argv;

	/* Remember environment vector for sub-shells */
	mainenv = envv;

	/* Garbage collect startup process */
	startup_gc = vsmk(1);

	/* Initialize Unicode database */
	joe_iswinit();
	
	/* Set up locale (determines character set of terminal) */
	joe_locale();
	fdefault.charmap = locale_map;
	pdefault.charmap = locale_map;

	/* Setup software virtual memory */
	vmem = vtmp();
	
	/* Create startup log buffer */
	startup_log = bfind_scratch("* Startup Log *");
	startup_log->internal = 1;
	startup_log->current_dir = vsncpy(NULL, 0, NULL, 0);
	obj_perm(startup_log->current_dir);

	/* Copy some environment variables to global variables */
	process_env();

	/* Try to get termcap entry before we get too far */
	if (!(cap = getcap(NULL, 9600, NULL, NULL))) {
		fprintf(stderr, joe_gettext(_("Couldn't load termcap/terminfo entry\n")));
		goto exit_errors;
	}

	/* Process JOERC file */
	if (joerc()) 
		goto exit_errors;

	{
		char buf[10];
		ptrdiff_t x;
		zlcpy(buf, SIZEOF(buf), "\"`\"	`  ");
		type_backtick = mparse(0, buf, &x, 0);
	}

	shell_kbd = mkkbd(kmap_getcontext("shell"));

#ifndef JOEWIN
	/* Is somebody piping something into JOE, or is stdin the tty? */
	if (!isatty(fileno(stdin)))
		/* If stdin is not /dev/tty, set flag so that
		   nopen opens /dev/tty instead of using stdin/stdout */
		idleout = 0;
#endif

	/* First scan of argv: process global options on command line */
	if (process_global_options()) {
		/* Show usage and exit. */
		return 0;
	}

	/* Enable mouse if we're an xterm and mouse option was given in rc
	 * file or as a command line option */
	setup_mouse();

	/* Setup tty handler (sets cbreak mode, turns off cooked) */
	if (!(main_scrn = nopen(cap)))
		goto exit_errors;

	/* Initialize windowing system */
	maint = screate(main_scrn);

	/* Read in ~/.joe_state file */
	load_state();

	/* Read files given on command line and process local options */
	process_args();

	/* Show startup log if there were any messages */
	show_startup_log();

	/* Initialize color scheme */
	init_colors();

	/* Turn on help if requested by global option */
	if (helpon) {
		help_on(maint);
	}

	/* Display startup message unless disabled by global option */
	if (!nonotice) {
		if (xmsg) {
			xmsg = stagen(NULL, (BW *)(lastw(maint)->object), joe_gettext(xmsg), ' ');
			msgnw(((BASE *)lastw(maint)->object)->parent, xmsg);
		} else {
			msgnw(((BASE *)lastw(maint)->object)->parent,
#ifndef JOEWIN
			  vsfmt(NULL, 0, joe_gettext(_("\\i** Joe's Own Editor v%s ** (%s) ** Copyright %s 2015 **\\i")),VERSION,locale_map->name,(locale_map->type ? "©" : "(C)")));
#else
			  "\\i" JW_VERSION_BANNER "\\i");
#endif
		}
	}

	/* Setup reading in from stdin to first window if something was
	   piped into JOE */
	setup_pipein();

	/* Clean up startup gargbage */
	obj_free(startup_gc);

#ifdef JOEWIN
	/* Rendezvous.  Wait until the UI end is ready before we get going. */
	jwRendezvous(JW_TO_EDITOR, JW_TO_UI);

	/* Send palette. */
	jwSendPalette();
#endif

#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
    if(startup_directory){mj_context_directory((BW *)maint->curwin->object,startup_directory);joe_free(startup_directory);startup_directory=NULL;}
#endif

	/* Run the editor */
	edloop();

	/* Write ~/.joe_state file */
	save_state();

	/* Delete all buffers so left over locks get eliminated */
	brmall();

	/* Delete temporary software virtual memory file */
	vclose(vmem);

	/* Close terminal (restores mode) */
	nclose(main_scrn);

	if (exmsg && !noexmsg) {
		fprintf(stderr, "\n%s\n", exmsg);
	} else if (notite) {
		fprintf(stderr, "\n");
	}

	return 0;

exit_errors:

	/* Write out error log to console if we are exiting with errors. */
	if (startup_log && startup_log->eof->byte)
		bsavefd(startup_log->bof, 2, startup_log->eof->byte);
	
	return 1;
}

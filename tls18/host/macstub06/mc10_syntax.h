/* mc10_syntax.h -- (1.0) HOST ONLY: types and prototypes of the Toolbox
   calls Media Center 1.0 adds (Internet Config, GraphicsImporter, Navigation
   Services, StandardFile, TextEdit scrolling, controls, pictures, scrap).
   Declarations only, for gcc -fsyntax-only (syntax_mc08.sh). */
#ifndef MC10_SYNTAX_H
#define MC10_SYNTAX_H
typedef struct Picture { short picSize; Rect picFrame; } Picture, *PicPtr, **PicHandle;
typedef long Fixed;
typedef short CharParameter;
typedef unsigned short EventMask;
#define kUnresolvedCFragSymbolAddress 0
#define underline 4
typedef long ComponentResult;
typedef ComponentInstance GraphicsImportComponent;
typedef struct ICInstanceRec *ICInstance;
typedef OSType SFTypeList[4];
typedef struct { Boolean sfGood; Boolean sfReplacing; OSType sfType; FSSpec sfFile; short sfScript; } StandardFileReply;
typedef struct { Boolean validRecord; Boolean replacing; AEDesc selection; } NavReplyRecord;
typedef struct NavDialogOptions { short version; long dialogOptionFlags; } NavDialogOptions;
typedef pascal void (*ControlActionUPP)(ControlHandle c, short part);
#define HandleDataHandlerSubType 'hndl'
#define scrollBarProc 16
#define pushButProc 0
#define checkBoxProc 1
#define inUpButton 20
#define inDownButton 21
#define inPageUp 22
#define inPageDown 23
#define inThumb 129
#define kControlUpButtonPart 20
#define typeFSS 'fss '
#define movableDBoxProc 5
#define keyDownMask 8
#define mDownMask 2
OSStatus ICStart(ICInstance *inst, OSType creator);
OSStatus ICStop(ICInstance inst);
OSStatus ICLaunchURL(ICInstance inst, ConstStr255Param hint, const char *data, long len, long *selStart, long *selEnd);
OSErr GetGraphicsImporterForDataRef(Handle dataRef, OSType dataRefType, ComponentInstance *gi);
ComponentResult GraphicsImportGetNaturalBounds(ComponentInstance gi, Rect *r);
ComponentResult GraphicsImportSetGWorld(ComponentInstance gi, CGrafPtr port, GDHandle gd);
ComponentResult GraphicsImportSetBoundsRect(ComponentInstance gi, const Rect *r);
ComponentResult GraphicsImportDraw(ComponentInstance gi);
OSErr CloseComponent(ComponentInstance ci);
Boolean NavServicesAvailable(void);
OSErr NavChooseFolder(AEDesc *defLoc, NavReplyRecord *reply, NavDialogOptions *opt, void *ev, void *filter, void *ud);
OSErr NavDisposeReply(NavReplyRecord *reply);
OSErr NavGetDefaultDialogOptions(NavDialogOptions *opt);
OSErr AEGetNthPtr(const AEDesc *list, long index, DescType want, AEKeyword *kw, DescType *got, void *data, Size max, Size *actual);
void StandardGetFile(void *filter, short numTypes, SFTypeList types, StandardFileReply *reply);
void TESetText(const void *text, long length, TEHandle te);
void TEScroll(short dh, short dv, TEHandle te);
ControlHandle NewControl(WindowPtr w, const Rect *r, ConstStr255Param title, Boolean vis, short val, short min, short max, short proc, long ref);
short TrackControl(ControlHandle c, Point pt, ControlActionUPP action);
short FindControl(Point pt, WindowPtr w, ControlHandle *c);
void DisposeControl(ControlHandle c);
void DrawControls(WindowPtr w);
short GetControlMaximum(ControlHandle c);
void SetControlMaximum(ControlHandle c, short v);
PicHandle GetPicture(short id);
void DrawPicture(PicHandle p, const Rect *r);
OSErr PtrToHand(const void *src, Handle *h, long size);
long PutScrap(long len, ResType type, const void *src);
void SetItemCmd(MenuHandle m, short item, CharParameter cmd);
Boolean EventAvail(EventMask mask, EventRecord *ev);
Handle GetResource(ResType t, short id);
void GetDialogItem(DialogPtr d, short item, short *type, Handle *h, Rect *r);
void SysBeep(short d);
void FrameRect(const Rect *r);
void EraseRect(const Rect *r);
void PaintRect(const Rect *r);
void MoveTo(short h, short v);
void LineTo(short h, short v);
void BeginUpdate(WindowPtr w);
void EndUpdate(WindowPtr w);
void DisposeWindow(WindowPtr w);
void GlobalToLocal(Point *p);
short FindWindow(Point p, WindowPtr *w);
Boolean TrackGoAway(WindowPtr w, Point p);
void DragWindow(WindowPtr w, Point p, const Rect *bounds);
#endif

"""Generate the shared Qt icon resource from the vendored Lucide SVGs."""
from pathlib import Path
import re, subprocess, xml.etree.ElementTree as ET
root=Path(__file__).resolve().parent
groups={
'util':'wait1=loader-circle wait2=loader-circle wait3=loader-circle wait4=loader-circle',
'menu':'help=circle-help info=info messages=messages-square preferences=settings settings=sliders-horizontal stream=radio-tower playlist_menu=list-video exit=log-out',
'toolbar':'''faster=chevrons-right slower=chevrons-left skip_fw=fast-forward skip_back=rewind pause_b=pause play_b=play stop_b=square next_b=skip-forward previous_b=skip-back eject=eject fullscreen=maximize renderer=cast defullscreen=minimize extended=sliders-horizontal playlist=list-video snapshot=camera record=circle atob_nob=repeat atob_noa=repeat-1 frame=step-forward reverse=undo-2 clear=trash-2 atob=repeat-2 dvd_menu=disc-3 dvd_next=skip-forward dvd_prev=skip-back volume-high=volume-2 volume-medium=volume-1 volume-low=volume volume-muted=volume-x tv=tv tvtelx=captions slower2=minus faster2=plus''',
'buttons/playlist':'playlist_add=list-plus playlist_remove=list-minus repeat_off=repeat repeat_all=repeat repeat_one=repeat-1 shuffle_on=shuffle',
'type':'capture-card=video disc=disc-3 file-asym=file-video file-wide=film folder-grey=folder network=globe directory=folder-open file=file stream=radio-tower node=folder-tree playlist=list-video',
'':'update=refresh-cw go-next=arrow-right new=plus lock=lock-keyhole search_clear=x dropzone=import valid=check',
'prefsmenu/advanced':'audio=volume-2 codec=cpu extended=sliders-horizontal intf=panels-top-left playlist=list-video sout=radio-tower video=monitor-play',
'win7':'pause=pause prev=skip-back play=play next=skip-forward',
'sidebar':'disc=disc-3 playlist=list-video mtp=smartphone network=globe movie=film podcast=podcast music=music pictures=images screen=monitor library=library-big capture=video lan=network',
'addons':'default=blocks broken=unplug score=star addon_blue=blocks addon_cyan=blocks addon_green=blocks addon_magenta=blocks addon_red=blocks addon_yellow=blocks',
'glass':'pref0=panels-top-left pref1=volume-2 pref2=monitor-play pref3=captions pref4=cpu pref5=keyboard captions=captions open=folder-open overflow=ellipsis glass-down=chevron-down glass-up=chevron-up',
'qt':'SP_TitleBarMinButton=minus SP_TitleBarMaxButton=square SP_TitleBarNormalButton=copy SP_DialogOpenButton=folder-open SP_DialogSaveButton=save SP_DialogCancelButton=x SP_DialogCloseButton=x SP_DialogOkButton=check SP_DialogApplyButton=check SP_DialogResetButton=rotate-ccw SP_DialogHelpButton=circle-help SP_DialogDiscardButton=trash-2 SP_ArrowBack=arrow-left SP_ArrowForward=arrow-right SP_ArrowUp=arrow-up SP_ArrowDown=arrow-down SP_ArrowLeft=chevron-left SP_ArrowRight=chevron-right SP_FileDialogBack=arrow-left SP_FileDialogToParent=arrow-up SP_FileDialogNewFolder=folder-plus SP_FileDialogListView=list SP_FileDialogDetailedView=layout-list SP_DirIcon=folder SP_DirOpenIcon=folder-open SP_DirClosedIcon=folder SP_FileIcon=file SP_ComputerIcon=monitor SP_TrashIcon=trash-2 SP_DriveHDIcon=hard-drive SP_DriveNetIcon=network SP_DriveCDIcon=disc-3 SP_BrowserReload=refresh-cw SP_TitleBarCloseButton=x SP_LineEditClearButton=circle-x SP_MessageBoxInformation=info SP_MessageBoxQuestion=circle-help SP_MessageBoxWarning=triangle-alert SP_MessageBoxCritical=circle-alert SP_MediaPlay=play SP_MediaPause=pause SP_MediaStop=square SP_MediaSkipForward=skip-forward SP_MediaSkipBackward=skip-back',
}
def pairs(group):
    return dict(word.split('=') for word in groups[group].split())
if __name__=='__main__':
    dest=Path("glass-icons")
    dest.mkdir(exist_ok=True)
    tree=ET.parse("vlc.qrc")
    qrc=tree.getroot()
    def asset(group,key,name):
        svg=(root/'lucide'/(name+'.svg')).read_text()
        size=48 if group=='glass' else 24
        color='#f4f4f6'
        if key=='record':color='#ff626d'
        if key.startswith('addon_'):color={'blue':'#92b9ff','cyan':'#7fe4eb','green':'#88d7b4','magenta':'#dc98ff','red':'#fa8581','yellow':'#ffce87'}[key[6:]]
        primary=group=='toolbar' and key in ('play_b','pause_b')
        if primary:color='#18181b'
        svg=svg.replace('currentColor',color).replace('stroke-width="2"','stroke-width="1.85"')
        svg=svg.replace('width="24"','width="%d"'%size,1).replace('height="24"','height="%d"'%size,1)
        if key.startswith("pref") and group=="glass":svg=svg.replace('0 0 24 24','-4 -4 32 32')
        if group=='toolbar' and key in ('play_b','pause_b','stop_b','record','next_b','previous_b'):
            svg=svg.replace('fill="none"','fill="'+color+'"')
        if primary:
            start=svg.index('>',svg.index('<svg'))+1
            svg=svg[:start]+'<circle cx="12" cy="12" r="11" fill="#fafafa" stroke="none"/><g transform="translate(5 5) scale(.58333)">'+svg[start:].replace('</svg>','</g></svg>')
        if group=='toolbar' and key.startswith('atob'):
            svg=svg.replace('</svg>','<circle cx="10" cy="12" r="1" fill="'+('#ffc180' if key!='atob_nob' else 'none')+'" stroke="none"/><circle cx="14" cy="12" r="1" fill="'+('#ffc180' if key=='atob' else 'none')+'" stroke="none"/></svg>')
        if group=='util':
            start=svg.index('>',svg.index('<svg'))+1
            svg=svg[:start]+f'<g transform="rotate({90*int(key[-1])} 12 12)">'+svg[start:].replace('</svg>','</g></svg>')
        if key in ('glass-down','glass-up'):
            svg=svg.replace('0 0 24 24','4 7 16 10')
        path=dest/(group.replace('/','_')+'-'+key+'.svg')
        if not path.exists() or path.read_text()!=svg:path.write_text(svg)
        return str(path)
    for logo in qrc.findall("./qresource[@prefix='/logo']/file"):
        logo.text = str(root / "brand" / "cone.png")
    for g in qrc:
        group=g.get("prefix").strip('/')
        if group not in groups:continue
        mapping=pairs(group)
        for f in g:
            key=f.get("alias","").removesuffix(".svg")
            if key in mapping:f.text=asset(group,key,mapping[key])
    for group in ('glass','qt'):
        g=ET.SubElement(qrc,'qresource',prefix='/'+group)
        for key,name in pairs(group).items():
            f=ET.SubElement(g,'file',alias=key+'.svg')
            f.text=asset(group,key,name)
    tree.write('glass.qrc')
    header=''.join('case QStyle::'+key+':return QIcon(":/qt/'+key+'.svg");\n' for key in pairs('qt'))
    if not Path('iconmap.hpp').exists() or Path('iconmap.hpp').read_text()!=header:
        Path('iconmap.hpp').write_text(header)
        Path('qt.cpp').touch()
    subprocess.run(['rcc','-name','vlc','-o','glass-resources.tmp','glass.qrc'],check=True)
    tmp=Path('glass-resources.tmp')
    if not Path('resources.cpp').exists() or tmp.read_bytes()!=Path('resources.cpp').read_bytes():tmp.replace('resources.cpp')
    else:tmp.unlink()

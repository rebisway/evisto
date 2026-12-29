"""Translate display text without changing mission identifiers or saved data."""

from contextvars import ContextVar
from functools import lru_cache
from pathlib import Path
import math

from .settings import HIGH, graded

# Languages of Evisto: code given to ui.lang, name shown on the start screen.
LANGUAGES = (("en-us","English"),("fr-fr","Français"),("de-de","Deutsch"),("es-es","Español"),
             ("it-it","Italiano"),("nl-nl","Nederlands"),("pt-br","Português"))
FOLDER = Path(__file__).resolve().parents[2] / "assets" / "i18n"
LOCALE = ContextVar("wildlands_locale",default="en")


@lru_cache(maxsize=None)
def catalog(language):
    """Texts of a language, keyed by the English text. English has no file."""
    path = FOLDER / (language+".txt")
    entries = {}
    if path.is_file():
        for line in path.read_text(encoding="utf-8-sig").splitlines():
            if line.strip():
                source,target = line.split(" => ",1)
                entries[source.casefold()] = target
    return entries


def short_code(language):
    return str(language).lower()[:2]


def translate(text):
    if isinstance(text,str):
        return catalog(LOCALE.get()).get(text.casefold(),text)
    return text


def tr(text,*values):
    return translate(text).format(*(translate(value) for value in values))


class Stored:
    """Saved data which tells the wrapper about each write."""

    def __init__(self,ui):
        self.ui = ui

    def __getattr__(self,key):
        return getattr(self.ui.raw.data,key)

    def __getitem__(self,key):
        return self.ui.raw.data[key]

    def __setitem__(self,key,value):
        self.ui.stored = True
        self.ui.raw.data[key] = value


class LocalizedUI:
    """Interface of one frame: translated texts, shaders of the chosen quality and what the player did."""

    def __init__(self,ui,quality=HIGH):
        self.raw,self.quality = ui,quality
        self.data = Stored(self)
        self.pressed = self.stored = False    # a button was used, something was saved

    def __getattr__(self,key):
        return getattr(self.raw,key)

    def set_language(self,code):
        self.raw.lang = code

    def label(self,text,*args,**kwargs):
        return self.raw.label(translate(text),*args,**kwargs)

    def text(self,text,*args,**kwargs):
        return self.raw.text(translate(text),*args,**kwargs)

    def button(self,text,*args,**kwargs):
        used = self.raw.button(translate(text),*args,**kwargs)
        self.pressed = self.pressed or bool(used)
        return used

    @staticmethod
    def facing(draw,eye):
        """A ball of light, turned to the camera."""
        x,y,z = (a-b for a,b in zip(eye,draw["at"]))
        yaw,pitch = math.atan2(x,z),-math.atan2(y,math.hypot(x,z))
        return {**{key:value for key,value in draw.items() if key!="glow"},"turn":(yaw/math.tau,pitch/math.tau,0)}

    def scene3d(self,draws,**kwargs):
        draws = [self.facing(draw,kwargs["eye"]) if isinstance(draw,dict) and "glow" in draw else draw
                 for draw in draws]
        return self.raw.scene3d(draws,**{**kwargs,"shader":graded(kwargs["shader"],self.quality)})

    def combo(self,label,index,items):
        return self.raw.combo(translate(label),index,[translate(item) for item in items])

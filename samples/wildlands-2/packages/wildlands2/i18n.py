"""Translate display text without changing mission identifiers or saved data."""

from contextvars import ContextVar
from functools import lru_cache
from pathlib import Path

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


class LocalizedUI:
    def __init__(self,ui):
        self.raw = ui

    def __getattr__(self,key):
        return getattr(self.raw,key)

    def set_language(self,code):
        self.raw.lang = code

    def label(self,text,*args,**kwargs):
        return self.raw.label(translate(text),*args,**kwargs)

    def text(self,text,*args,**kwargs):
        return self.raw.text(translate(text),*args,**kwargs)

    def button(self,text,*args,**kwargs):
        return self.raw.button(translate(text),*args,**kwargs)

    def combo(self,label,index,items):
        return self.raw.combo(translate(label),index,[translate(item) for item in items])

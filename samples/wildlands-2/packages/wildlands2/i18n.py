"""Translate display text without changing mission identifiers or saved data."""

from contextvars import ContextVar
from pathlib import Path


def load_french():
    path = Path(__file__).resolve().parents[2] / "assets" / "i18n" / "fr.txt"
    entries = {}
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        if line.strip():
            source,target = line.split(" => ",1)
            entries[source.casefold()] = target
    return entries


FRENCH = load_french()
LOCALE = ContextVar("wildlands_locale",default="en")


def translate(text):
    if LOCALE.get()=="fr" and isinstance(text,str):
        return FRENCH.get(text.casefold(),text)
    return text


def tr(text,*values):
    return translate(text).format(*(translate(value) for value in values))


class LocalizedUI:
    def __init__(self,ui):
        self.raw = ui

    def __getattr__(self,key):
        return getattr(self.raw,key)

    def label(self,text,*args,**kwargs):
        return self.raw.label(translate(text),*args,**kwargs)

    def text(self,text,*args,**kwargs):
        return self.raw.text(translate(text),*args,**kwargs)

    def button(self,text,*args,**kwargs):
        return self.raw.button(translate(text),*args,**kwargs)

    def combo(self,label,index,items):
        return self.raw.combo(translate(label),index,[translate(item) for item in items])

# Notice d'utilisation (GitHub Pages)

`docs/index.html` est généré : ne le modifiez pas à la main. Le texte (français et anglais côte à
côte) est dans `gen_manual.py`, la mise en page dans `manual.css`, les bascules de langue et de
thème dans `manual.js`.

```bash
python3 scripts/manual/gen_manual.py scripts/manual/manual.css scripts/manual/manual.js > docs/index.html
```

Paramètres d'URL utiles pour un lien direct : `?lang=en`, `?theme=light`.

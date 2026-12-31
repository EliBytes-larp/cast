# cast

A Minimal X11 app launcher meant to be dmenu's oppressor. 

## Build

```sh
make clean install
```

## Use

```sh
cast
```

## Config

Edit `spell.h`, then rebuild.

- font, colors, prompt
- window width, lines, padding, border
- keybinds
- custom apps

```c
static const App apps[] = {
	{ "My App", "~/apps/myapp", "./myapp" },
	{0},
};
```

# The project's page

## Overview

One page about the program for people who look for it on the web: `https://marekdovjak.github.io/su27-flanker-reborn/`,
served by GitHub Pages from `docs/` of the branch `main`. Its purpose is to be found by the name
"su27-flanker-reborn" and to lead to the repository: a search engine takes a new page into its index sooner when it can
be asked to, and a page at `github.com` cannot be verified in Google's Search Console, this one can.

## Scope

Owns: the page, its files and how it is published and registered. Does not own: what the page says of the program
(`README.md`, whose short form it is, and `video.md` for the list of what is better), the pictures (`video.md` "The
readme's pictures").

## Key Files

- `docs/index.html` — the whole page: its text, style and the data for search engines; no script and no font of others.
- `docs/sitemap.xml` — the page's address, given to the Search Console.
- `docs/googleb1edb9b9cb9fbd96.html` — Google's proof that the page is Marek's ("Publishing"); its name and content are
  Google's.
- `docs/favicon.ico` — a copy of `src/app/windows/reborn.ico` (`build.md` "The icon"); copied again when that changes.
- `docs/.nojekyll` — GitHub serves the files as they are.

## Rules

- **What the page says is the readme's**: a change of the readme's list, platforms, steps or the video's address is made
  here in the same step. The page has Linux in one line until a release has its package. One thing is the page's alone:
  the iPad, the iPhone and Android, which the readme does not name
  (`decisions.md`, 2026-12-30). The page names no version; its links go to the latest release.
- **Only the readme's pictures** (`docs/pictures/`, `original.md`): none of its own.
- **Everything in `docs/` is on the web** once pushed; the project's own docs are in `.claude/docs/`.
- The repository's name stands in the title, the description and the text as "su27-flanker-reborn", since that is what
  the video tells people to look for.
- The video plays from `youtube-nocookie.com`; nothing else is loaded from elsewhere.

## Looking at it

`python -m http.server 8127 --bind 127.0.0.1 --directory docs`, then `http://127.0.0.1:8127/`. Opened as a file, the page
is the same but the video may refuse to play. It is laid out for a phone (375 points), a tablet and a wide window.

## Publishing (Marek's steps)

1. Push `main`. On GitHub: Settings, Pages, "Deploy from a branch", `main` and `/docs`.
2. The repository's "About": the page's address as the website.
3. Google's Search Console: a property of the kind "URL prefix" with the page's address, verified by Google's
   HTML file in `docs/` (the tag `google-site-verification` in the page's head is its second way); both stay there, since
   Google looks for them again. Then "URL inspection", "Request indexing", and `sitemap.xml` under "Sitemaps".

State (2026-12-26): published, verified and, by the Search Console, in Google's index. It also says that it could
not read `sitemap.xml`, though the file is served and valid; others report the same of pages at `github.io`. Nothing
depends on it: the one page was given to Google by its address.

Google promises no time and no place in the results.

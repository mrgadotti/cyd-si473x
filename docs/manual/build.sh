#!/bin/sh
# Rebuilds docs/manual-en.pdf, docs/manual-pt-br.pdf and docs/manual-de.pdf from the HTML sources in this folder.
# Needs google-chrome. The images are in img/, the style in manual.css.
set -e
here=$(cd "$(dirname "$0")" && pwd)
out=$(dirname "$here")
for lang in en pt-br de; do
  google-chrome --headless=new --no-pdf-header-footer --print-to-pdf="$out/manual-$lang.pdf" "file://$here/$lang.html"
done

// Pages of the user manual (RQ-DOC-002, DEC-DOC-002). The text comes from Pandoc, in the file body.typ beside this one.
#let version = sys.inputs.version
#let ink = rgb("#2b2a28")
#let soft = rgb("#6a6861")
#let accent = rgb("#b8721a")
#let rule = rgb("#c4c1b8")

#set document(title: "Xplorer User Manual", author: "Xplorer")
#set text(font: "Arimo", size: 10.5pt, fill: ink, lang: "en")
#set par(leading: 0.68em, spacing: 1.05em)
#set list(spacing: 0.75em)
#set enum(spacing: 0.75em)

// What Pandoc writes for a glossary
#show terms: it => for entry in it.children {
  block(above: 1em, breakable: false)[*#entry.term* #block(above: 0.5em, inset: (left: 1.2em), entry.description)]
}
// Arimo is there without its italic: the texts of the systems are told apart by their colour
#show emph: it => text(fill: accent, it.body)

#show link: set text(fill: rgb("#2f74b5"))
#show raw: set text(font: "DejaVu Sans Mono", size: 9pt)
#show raw.where(block: true): it => block(width: 100%, fill: rgb("#f4f2ec"), inset: 9pt, radius: 3pt, it)

#set heading(numbering: none)
#show heading.where(level: 1): it => block(above: 2.6em, below: 1.1em, sticky: true, width: 100%,
  stroke: (top: 0.75pt + rule), inset: (top: 1em), text(size: 21pt, fill: accent, it.body))
#show heading.where(level: 2): it => block(above: 1.7em, below: 0.9em, sticky: true, text(size: 14pt, it.body))

#set table(stroke: (x, y) => (bottom: if y == 0 { 1pt + ink } else { 0.5pt + rule }), inset: (x: 6pt, y: 6pt))
#show table.cell.where(y: 0): strong
#show table.cell: set align(left)
#show table.cell: set par(justify: false)
#show figure.where(kind: table): set figure.caption(position: top)
#show figure: set block(above: 1.4em, below: 1.4em)
#show figure.caption: it => text(size: 9pt, fill: soft, it.body)
#show figure.where(kind: table): set align(left)
#show figure.where(kind: table): set block(breakable: false)

// Cover
#page(margin: 2.5cm, footer: none)[
  #v(3.2cm)
  #text(size: 40pt, weight: "bold")[Xplorer]
  #v(-0.6em)
  #text(size: 19pt, fill: accent)[User manual]
  #v(0.4em)
  #text(size: 12pt, fill: soft)[Editor for the Oberheim Xpander and Matrix-12 \ Application and VST3 plugin]
  #v(1.4cm)
  #image("/docs/assets/README.XplorerFullScreen.jpg", width: 100%)
  #v(1fr)
  #text(size: 10pt, fill: soft)[Version #version]
]

#set page(paper: "a4", margin: (x: 2.3cm, top: 2.2cm, bottom: 2.2cm), footer: context [
  #set text(size: 8.5pt, fill: soft)
  Xplorer #version #h(1fr) #counter(page).display()
])

#show outline.entry.where(level: 1): set block(above: 1.1em)
#show outline.entry.where(level: 1): strong
#outline(title: [Contents], depth: 2, indent: 1.2em)
#pagebreak()

#include "/docs/manual/tools/body.typ"

// Index: each word with its pages, once each, which lead to the place
#heading(level: 1)[Index]
#context {
  let pages = (:)
  for mark in query(<entry>) {
    let number = counter(page).at(mark.location()).first()
    let found = pages.at(mark.value, default: (:))
    if str(number) not in found { found.insert(str(number), mark.location()) }
    pages.insert(mark.value, found)
  }
  let lines = pages.keys().sorted(key: lower).map(word => block(above: 0.7em, below: 0.7em, breakable: false)[
    #word #h(0.6em) #pages.at(word).pairs().map(((number, place)) => link(place, number)).join(", ")])
  let half = calc.ceil(lines.len() / 2)
  grid(columns: (1fr, 1fr), gutter: 1.5em, lines.slice(0, half).join(), lines.slice(half).join())
}

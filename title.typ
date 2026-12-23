#let arguments(..args, year: auto) = args.named()

#let sign-row(role, position, name) = grid(
  columns: (1fr, 4cm, 4.5cm),
  column-gutter: 0.6cm,
  row-gutter: 3pt,
  align: (left + bottom, center + bottom, right + bottom),
  [#role #position], line(length: 100%, stroke: 0.5pt), [#name],
  [], text(size: 10pt)[подпись, дата], [],
)

#let template(
  ministry: none,
  organization: (full: none, short: none),
  institute-number: "3",
  faculty: none,
  department-number: "307",
  department: none,
  report-type: "Отчёт",
  about: none,
  bare-subject: false,
  subject: none,
  manager: (name: none, position: none),
  performer: none,
  ..rest,
) = {
  set par(justify: false, first-line-indent: 0pt)

  align(center)[
    #ministry \
    #organization.full \
    #organization.short \
    #v(0.6em)
    #if faculty != none [Институт № #institute-number --- «#faculty» \ ]
    #if department != none [Кафедра #department-number --- «#department»]
  ]

  v(1fr)

  align(center)[
    #text(weight: "bold")[#upper(report-type)] \
    #upper(about) \
    #if not bare-subject or subject != none [по теме \ ]
    #upper(subject)
  ]

  v(1fr)

  if performer != none {
    sign-row([Выполнил:], performer.at("position", default: none),
             performer.at("name", default: none))
    v(1.2em)
  }
  if manager != none and manager.at("name", default: none) != none {
    sign-row([Принял:], manager.at("position", default: none), manager.at("name"))
  }

  v(0.5fr)
}

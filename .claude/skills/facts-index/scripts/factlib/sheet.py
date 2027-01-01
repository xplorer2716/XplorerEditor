"""Rows of an ODS or XLSX spreadsheet (RQ-IDX-001, RQ-IDX-003, DEC-IDX-005)."""
from .inventory import file_fact
from .model import Draft

ROW_KIND = "row"
XLSX_SUFFIX = ".xlsx"
MAX_REPEAT = 100


def _cells(row):
    """Cell texts of a row, repeated and merged cells expanded (RQ-IDX-001)."""
    from odf import teletype
    from odf.namespaces import TABLENS

    values, merged = [], ""
    for cell in row.childNodes:
        repeat = min(int(cell.attributes.get((TABLENS, "number-columns-repeated"), 1)), MAX_REPEAT)
        if cell.qname[1] == "covered-table-cell":
            values += [merged] * repeat
        else:
            merged = " ".join(teletype.extractText(cell).split())
            values += [merged] * repeat
    return values


def _is_data(cells):
    """A data row has a label and at least one number (RQ-IDX-001)."""
    return bool(cells[0]) and any(cell[:1].isdigit() for cell in cells[1:])


def _headers(rows):
    """Column names, joined over the header rows just above the data (RQ-IDX-001)."""
    width = max(map(len, rows))
    padded = [row + [""] * (width - len(row)) for row in rows]
    return [" ".join(filter(None, column)) for column in zip(*padded)]


def _ods_tables(path):
    """Yields each table as (name, rows), a row being its number and its cells (RQ-IDX-003)."""
    from odf.opendocument import load
    from odf.table import Table, TableRow

    for table in load(str(path)).getElementsByType(Table):
        rows, position = [], 0
        for row in table.getElementsByType(TableRow):
            rows.append((position + 1, _cells(row)))
            position += int(row.getAttribute("numberrowsrepeated") or 1)
        yield table.getAttribute("name"), rows


def _xlsx_tables(path):
    """Yields each sheet as (name, rows), with the values of its formulas (RQ-IDX-003)."""
    from openpyxl import load_workbook

    for sheet in load_workbook(path, data_only=True).worksheets:
        yield sheet.title, [(number, ["" if value is None else " ".join(str(value).split()) for value in values])
                            for number, values in enumerate(sheet.iter_rows(values_only=True), 1)]


def extract(file):
    """One fact for the file, then one per data row, each value with its column name (RQ-IDX-001)."""
    facts = [file_fact(file)]
    read = _xlsx_tables if file.path.suffix.lower() == XLSX_SUFFIX else _ods_tables
    for name, rows in read(file.path):
        pending, headers = [], []
        for number, cells in rows:
            if not any(cells):
                pending = []
            elif not _is_data(cells):
                pending.append(cells)
            else:
                headers = _headers(pending) if pending else headers
                pending = []
                values = [f"{header}={cell}" for header, cell in zip(headers[1:], cells[1:]) if cell]
                facts.append(Draft(f"{name}/{cells[0]}", f"sheet {name} row {number}", ROW_KIND, cells[0], "; ".join(values)))
    return facts

"""Puts blank lines between the logical blocks of clang-formatted (Allman) C++. Only ever adds blank lines.

The rules: .claude/docs/build.md "The style". Run it after clang-format, which leaves the lines it adds.

Usage: blank_lines.py [--check] [file...]    without files: every C++ file of the repository but third_party's
--check writes nothing and exits with 1 when a file wants a blank line.
"""
import re
import subprocess
import sys

CONTROL = re.compile(r'(if|for|while|do|switch|try)\b')
JUMP = re.compile(r'(return|break|continue|goto|throw|co_return)\b')
DECL_WORD = re.compile(r'(static|const|constexpr|constinit|auto|using|typedef|struct|class|enum|union|unsigned|signed|'
                       r'thread_local|static_assert|volatile|extern|namespace|template)\b')
NOT_TYPE = re.compile(r'(return|delete|throw|goto|new|else|case|default|co_await|co_yield|co_return)\b')
DECL = re.compile(r'(::)?[A-Za-z_][\w:]*\s*(<>)?[\w:]*\s*(const\b\s*)?([&*]+\s*(const\b\s*)?|\s)[A-Za-z_]\w*\s*([;=,({\[]|$)')


def scan(lines):
    """The lines' code with the comments and the texts taken out; which begin inside a raw string or a comment."""
    out, inside = [], []
    raw = None
    comment = False
    for line in lines:
        inside.append(raw is not None or comment)
        code = []
        i = 0
        while i < len(line):
            if raw is not None:
                end = line.find(raw, i)
                if end < 0:
                    break
                i = end + len(raw)
                raw = None
                code.append('""')
                continue
            if comment:
                end = line.find('*/', i)
                if end < 0:
                    break
                i = end + 2
                comment = False
                continue
            two = line[i:i + 2]
            if two == '//':
                break
            if two == '/*':
                comment = True
                i += 2
                continue
            start = re.match(r'(?:u8|[uUL])?R"([^(\s]*)\(', line[i:])
            if start and (i == 0 or not (line[i - 1].isalnum() or line[i - 1] == '_')):
                raw = ')' + start.group(1) + '"'
                i += start.end()
                continue
            char = line[i]
            if char == '"' or (char == "'" and not (i > 0 and line[i - 1].isalnum() and
                                                     re.match(r"'[0-9A-Fa-f]", line[i:]) and
                                                     re.search(r"\b\d[\w']*$", line[:i]))):
                k = i + 1
                while k < len(line) and line[k] != char:
                    k += 2 if line[k] == '\\' else 1
                code.append(char + char)
                i = k + 1
                continue
            code.append(char)
            i += 1
        out.append(''.join(code).strip())
    return out, inside


def without_templates(text):
    before = None
    while before != text:
        before = text
        text = re.sub(r'<[^<>();]*(\([^<>();]*\))?[^<>();]*>', '\x01', text)
    return text.replace('\x01', '<>')


def kind_of(text):
    if CONTROL.match(text):
        return 'control'
    if JUMP.match(text):
        return 'jump'
    if DECL_WORD.match(text):
        return 'decl'
    if not NOT_TYPE.match(text) and DECL.match(without_templates(text)):
        return 'decl'
    return 'other'


class Statement:
    def __init__(self, first, kind):
        self.first = first  # its first line, its comments among them
        self.start = first
        self.last = first
        self.kind = kind
        self.block = False  # has a block of its own (a control, a function, a type, a lambda)
        self.text = ''


class Block:
    def __init__(self, kind):
        self.kind = kind  # code, switch, type, namespace, data
        self.items = []  # Statement, or ('label', first, line)


def head_kind(text):
    if re.match(r'(inline\s+)?namespace\b|extern ""$', text):
        return 'namespace'
    if re.search(r'(=|,|\(|\{|return)$', text):
        return 'data'
    if re.match(r'switch\b', text):
        return 'switch'
    plain = without_templates(re.sub(r'^template\s*', '', without_templates(text)))
    plain = re.sub(r'^(<>\s*)+', '', plain)
    if re.match(r'(typedef\s+|static\s+|constexpr\s+|const\s+|inline\s+)*enum\b', plain) and '(' not in plain:
        return 'data'
    if re.match(r'(typedef\s+|static\s+|constexpr\s+|const\s+|inline\s+)*(struct|class|union)\b', plain):
        if not re.search(r'\w\s*\([^)]*\)\s*(const|noexcept|override)?$', re.sub(r'alignas\s*\([^)]*\)', '', plain)):
            return 'type'
    return 'code'


def layout(lines):
    """The set of the lines that want a blank line before them."""
    code, inside = scan(lines)
    wanted = set()
    stack = [Block('namespace')]
    depths = []  # the paren depth outside each open block
    current = [None]  # the statement being read in each open block
    pending = None  # the first of the comments waiting for their statement
    parens = 0
    saved = []  # the state at each #if, for its #else

    def place(item, first):
        block = stack[-1]
        block.items.append(item)

    def finish(last):
        current[-1].last = last
        current[-1] = None

    index = 0
    count = len(lines)
    while index < count:
        text = code[index]
        stripped = lines[index].strip()
        if inside[index] and not text:
            index += 1
            continue
        if not stripped:
            pending = None if current[-1] is None else pending
            index += 1
            continue
        if stripped.startswith('#') and not inside[index]:
            begin = index
            while lines[index].rstrip().endswith('\\') and index + 1 < count:
                index += 1
            word = re.match(r'#\s*(\w*)', stripped).group(1)
            free = current[-1] is None or (current[-1].text == '' and current[-1].block)
            if word in ('if', 'ifdef', 'ifndef'):
                saved.append((list(stack), list(depths), list(current), parens, free))
                if free:
                    current[-1] = None
                    stack[-1].items.append(('open', pending if pending is not None else begin, begin))
            elif word in ('else', 'elif') and saved:
                old = saved[-1]
                stack[:], depths[:], current[:], parens = list(old[0]), list(old[1]), list(old[2]), old[3]
                if old[4]:
                    current[-1] = None
                    stack[-1].items.append(('between', begin, begin))
            elif word == 'endif' and saved:
                old = saved.pop()
                if old[4] and len(stack) == len(old[0]) and free:
                    current[-1] = None
                    stack[-1].items.append(('close', begin, begin))
            elif free:
                stack[-1].items.append(('directive', begin, begin))
            pending = None
            index += 1
            continue
        if not text:  # a comment alone on its line
            waits = current[-1] is not None and current[-1].text != ''
            if not waits and pending is None:
                items = stack[-1].items
                before = items[-1] if items else None
                deep = len(lines[index]) - len(lines[index].lstrip())
                if isinstance(before, Statement) and before.last == index - 1:
                    own = len(lines[before.start]) - len(lines[before.start].lstrip())
                    if deep > own and '//' in lines[index - 1]:
                        before.last = index  # the comment at the end of the line above goes on
                        index += 1
                        continue
                pending = index
            index += 1
            continue

        block = stack[-1]
        if block.kind == 'data':
            for char in text:
                if char == '{':
                    stack.append(Block('data'))
                    depths.append(parens)
                    current.append(None)
                elif char == '}':
                    stack.pop()
                    parens = depths.pop()
                    current.pop()
                    if stack[-1].kind != 'data':
                        break
                elif char == '(':
                    parens += 1
                elif char == ')':
                    parens -= 1
            if stack[-1].kind != 'data' and current[-1] is not None:
                parens += text[text.rfind('}'):].count('(') - text[text.rfind('}'):].count(')')
                current[-1].text += ' ' + text[text.rfind('}') + 1:] + '}'
                if text.endswith(';') and parens == 0:
                    finish(index)
            pending = None
            index += 1
            continue

        # a statement that ended with a block goes on with else, catch or a do's while
        statement = current[-1]
        if statement is not None and statement.text == '' and statement.block:
            if re.match(r'(else|catch)\b', text):
                pending = None
            else:
                current[-1] = None
                statement = None

        if text.startswith('}'):
            if len(stack) > 1:
                if pending is not None and stack[-1].kind == 'code':
                    stack[-1].items.append(('comment', pending, pending))
                pending = None
                judge(stack.pop(), wanted, lines)
                parens = depths.pop()
                current.pop()
                rest = text[1:].strip()
                statement = current[-1]
                if statement is not None:
                    statement.last = index
                    parens += rest.count('(') - rest.count(')')
                    if rest == '':
                        if parens == 0 and statement.kind != 'type':
                            statement.text = ''
                    elif rest.endswith(';') and parens == 0:
                        finish(index)
                    else:
                        statement.text += ' }' + rest
                        if rest.endswith('{'):
                            stack.append(Block('data'))
                            depths.append(parens - 0)
                            current.append(None)
            index += 1
            continue

        if statement is None and re.match(r'else\b', text) and block.items and isinstance(block.items[-1], Statement):
            statement = block.items[-1]  # the else of an if without braces
            statement.text = ''
            current[-1] = statement
            pending = None

        if statement is None:
            label = (re.match(r'(case\b.*|default\s*):$', text) if block.kind == 'switch'
                     else re.match(r'(public|private|protected|signals)\s*:$', text) if block.kind == 'type'
                     else None)
            if label or (block.kind == 'switch' and re.match(r'case\b', text) and text.endswith(':')):
                block.items.append(('label', pending if pending is not None else index, index))
                pending = None
                index += 1
                continue
            first = pending if pending is not None else index
            statement = Statement(first, 'bare' if text == '{' else kind_of(text))
            statement.start = index
            block.items.append(statement)
            current[-1] = statement
            pending = None

        if text == '{':
            kind = head_kind(statement.text) if statement.text else 'code'
            if kind != 'data':
                statement.block = True
            if kind == 'type':
                statement.kind = 'type'
            stack.append(Block(kind))
            depths.append(parens)
            current.append(None)
            index += 1
            continue

        statement.text = (statement.text + ' ' + text).strip()
        statement.last = index
        braces = 0
        opened = []
        for char in text:
            if char == '(':
                parens += 1
            elif char == ')':
                parens -= 1
            elif char == '{':
                opened.append(parens)
            elif char == '}' and opened:
                parens = opened.pop()
        if opened:
            for outside in opened:
                stack.append(Block('data'))
                depths.append(outside)
                current.append(None)
        elif text.endswith(';') and parens == 0:
            finish(index)
        index += 1
    while stack:
        judge(stack.pop(), wanted, lines)
    if saved:
        raise ValueError('an #if without its end')
    return {line for line in wanted if line > 0 and lines[line - 1].strip() and not inside[line]}


def small(statement):
    return statement.last == statement.first


def judge(block, wanted, lines):
    items = block.items
    if block.kind == 'data':
        return
    if block.kind == 'switch':
        sections = []
        for item in items:
            if isinstance(item, tuple) and item[0] == 'label':
                if not sections or sections[-1][1]:
                    sections.append([item, []])
            elif sections:
                sections[-1][1].append(item)
        if any(len(body) > 2 or any(isinstance(s, Statement) and s.block for s in body) for _, body in sections):
            for label, _ in sections[1:]:
                wanted.add(label[1])
    # the statements between two edges (the block's ends, a label, a directive's branch), for the pairs left together
    before = None
    for place, item in enumerate(items):
        if before is None:
            before = item
            continue
        first = item.first if isinstance(item, Statement) else item[1]
        if wants(block, items, place, before, item):
            wanted.add(first)
        before = item


def edge(item):
    return isinstance(item, tuple) and item[0] in ('label', 'open', 'between', 'close')


def wants(block, items, place, before, item):
    if isinstance(before, tuple):
        if before[0] in ('open', 'between', 'label'):
            return False
        if before[0] == 'close':
            return not (isinstance(item, tuple) and item[0] in ('close', 'between'))
        return False
    if isinstance(item, tuple):
        if item[0] == 'open':
            return True
        if item[0] == 'label':
            return block.kind == 'type'
        return item[0] == 'comment'
    if before.block or item.block:
        return True
    if block.kind not in ('code', 'switch'):
        return False
    if item.first != item.start or item.kind == 'control' or before.kind == 'control':
        return True
    if item.kind == 'jump':
        if block.kind == 'switch' and item.text.startswith('break'):
            return False
        alone = place < 2 or edge(items[place - 2])
        return not (alone and small(before) and before.kind != 'decl')
    return (before.kind == 'decl') != (item.kind == 'decl')


def main():
    names = sys.argv[1:]
    check = '--check' in names
    names = [name for name in names if name != '--check']
    if not names:
        listed = subprocess.run(['git', 'ls-files', '*.cpp', '*.h', '*.mm', ':!third_party'], capture_output=True,
                                text=True, check=True)
        names = listed.stdout.split()
    changed = failed = 0
    for name in names:
        with open(name, 'rb') as file:
            data = file.read().decode('utf-8')
        end = '\r\n' if '\r\n' in data else '\n'
        lines = data.split(end)
        try:
            wanted = layout(lines)
        except Exception as error:
            print(f'{name}: left as it is ({type(error).__name__}: {error})')
            failed += 1
            continue
        if not wanted:
            continue
        changed += 1
        print(f'{name}: {len(wanted)} blank lines')
        if not check:
            out = []
            for number, line in enumerate(lines):
                if number in wanted:
                    out.append('')
                out.append(line)
            with open(name, 'wb') as file:
                file.write(end.join(out).encode('utf-8'))
    return 1 if failed or (check and changed) else 0


sys.exit(main())

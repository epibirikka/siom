# siom

Really small homemade s-expression reader.

## Language Features

#### Identifier
```python
numbers_after_allowed123 _underscore_front_allowed
```
Grammar: `[A-Za-z_][A-Za-z0-9_]+`

#### Comment
```python
# this is a one line comment
```
Grammar: `#*.`

#### Lists
```lisp
([{}])
```
It is up to the tree walker to ignore or consider the list symbols.

### Strings
```
'''\
Multiline strings!
'''
```

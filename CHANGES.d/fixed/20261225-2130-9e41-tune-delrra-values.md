- `rrdtool tune DELRRA:` damaged the RRAs behind the deleted one: values were
  lost, and others appeared at wrong times. Only deleting the last RRA was
  safe. Files that were changed this way before stay damaged. @oetiker

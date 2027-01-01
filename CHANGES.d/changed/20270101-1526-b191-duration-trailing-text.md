- Text after the suffix of a duration was ignored: `rrdtool create --step 1m30s`
  used a step of one minute. Such values are now refused with "value has
  trailing garbage". This applies to the step, heartbeat and rows of
  `create`, to `fetch -r` and to the rrdcached options `-w`, `-z` and `-f`.
  @oetiker

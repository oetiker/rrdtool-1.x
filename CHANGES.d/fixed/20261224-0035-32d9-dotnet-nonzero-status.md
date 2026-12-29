- In the .NET binding, `Update()` and `Xport()` returned as if they had
  worked when rrdcached could not be reached. They, and the other calls
  that report success with 0, now throw `RrdException` with "Unable to
  connect to rrdcached: ...". @oetiker

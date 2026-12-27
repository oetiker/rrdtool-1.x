- rrdcached answered a `FETCH` or `FETCHBIN` for an unknown column with
  an error message that named the file from memory it had already freed,
  and leaked the file name when such a request failed for a bad start or
  end time or could not be read. @Jellyfrog

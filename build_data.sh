rm data/* -rf
mkdir data

r="data"
function copy_dir {
  for f in ${1}/*; do
    _f=${f/data/$r}
    if [ -d "$f" ]; then
        mkdir $_f
        copy_dir $f
    else
      if [[ "$f" == *.json ]] 
      then
        minify -o $_f $f
      elif [[ "$f" == *.html ]] 
      then
        minify -o $_f $f
      elif [[ "$f" == *.css ]] 
      then
        minify -o $_f $f
      elif [[ "$f" == *.js ]] 
      then
        minify -o $_f $f
      elif [[ "$f" == *.htm ]] 
      then
        minify -o $_f $f  
      else
        cp $f $_f
      fi
    fi
  done
}

copy_dir "data_source"

